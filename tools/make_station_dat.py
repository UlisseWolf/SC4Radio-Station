"""Packs a radio station folder into one .sc4radio file for SC4Radio-Station.

    python tools/make_station_dat.py "path/to/Jazz FM" [--out dist]

Reads the MP3 files directly in the station folder (the music), the MP3 files
in its DJ, Jingle and Commercials subfolders (like the game's stations) and its
logo (logo.png, or the first .png/.jpg/.jpeg/.bmp/.gif), and writes

    <out>/Jazz FM/Jazz FM.sc4radio

Copy that folder into a folder of Plugins (e.g. Plugins/075-my-plugins/), zip it
to share the station, or ship the .sc4radio file with sc4pac. The folder name is
the station name, stored in the pack.

The file is a DBPF 1.0 archive (index 7.0, nothing compressed), see
src/StationPack.h:
    0x5AD10CA0 / 0x5AD10CA3 / 1..n  the music, MP3 files as they are
    0x5AD10CA4 / 0x5AD10CA3 / n..   DJ announcements
    0x5AD10CA5 / 0x5AD10CA3 / n..   jingles
    0x5AD10CA6 / 0x5AD10CA3 / n..   commercials   (instances unique across the four kinds)
    0x5AD10CA1 / 0x5AD10CA3 / 0     song list, UTF-8 lines "<instance hex>\\t<file name>"
    0x5AD10CA7 / 0x5AD10CA3 / 0     the station name, UTF-8 (the folder name; used by
                                    packs installed with sc4pac, whose folder has another name)
    0x5AD10CA2 / 0x5AD10CA3 / 0     the logo image
"""
import argparse
import re
import struct
import sys
from pathlib import Path

TYPE_SONG = 0x5AD10CA0
TYPE_SONG_LIST = 0x5AD10CA1
TYPE_LOGO = 0x5AD10CA2
TYPE_STATION_NAME = 0x5AD10CA7
GROUP = 0x5AD10CA3
# (type, subfolder, label): the subfolders are the ones the game's radio reads
CLIP_KINDS = [(0x5AD10CA4, "DJ", "DJ"), (0x5AD10CA5, "Jingle", "jingles"), (0x5AD10CA6, "Commercials", "commercials")]
IMAGE_TYPES = (".png", ".jpg", ".jpeg", ".bmp", ".gif")


def natural_key(name):
    return [int(p) if p.isdigit() else p.lower() for p in re.split(r"(\d+)", name)]


def find_logo(folder):
    logo = folder / "logo.png"
    if logo.is_file():
        return logo
    for ext in IMAGE_TYPES:
        for f in sorted(folder.iterdir(), key=lambda p: natural_key(p.name)):
            if f.is_file() and f.suffix.lower() == ext:
                return f
    return None


def mp3_files(folder):
    return sorted((f for f in folder.iterdir() if f.is_file() and f.suffix.lower() == ".mp3"), key=lambda p: natural_key(p.name))


def subfolder(folder, name):
    """Subfolder by name, ignoring case (DJ, dj, Dj...)."""
    for f in folder.iterdir():
        if f.is_dir() and f.name.lower() == name.lower():
            return f
    return None


def write_dbpf(path, entries):
    """entries: list of (type, group, instance, bytes)."""
    header_size = 0x60
    body = bytearray()
    index = bytearray()
    for type_, group, instance, data in entries:
        index += struct.pack("<IIIII", type_, group, instance, header_size + len(body), len(data))
        body += data
    if header_size + len(body) + len(index) >= 2**32:
        raise SystemExit("The station is too large for one file (4 GB): split it into two stations.")
    header = bytearray(header_size)
    header[0:4] = b"DBPF"
    struct.pack_into("<II", header, 0x04, 1, 0)                                          # file version 1.0
    struct.pack_into("<IIIII", header, 0x20, 7, len(entries), header_size + len(body), len(index), 0)  # index 7.0
    with open(path, "wb") as f:
        f.write(header)
        f.write(body)
        f.write(index)


def main():
    parser = argparse.ArgumentParser(description="Pack a station folder into a .sc4radio file.")
    parser.add_argument("folder", type=Path, help="station folder with the MP3 files (its name is the station name)")
    parser.add_argument("--out", type=Path, default=Path("dist"), help="output folder (default: dist)")
    args = parser.parse_args()

    folder = args.folder.resolve()
    if not folder.is_dir():
        sys.exit(f"Not a folder: {folder}")
    station = folder.name
    songs = mp3_files(folder)
    if not songs:
        sys.exit(f"No MP3 files directly in {folder}")

    entries = []
    lines = []
    counts = {}
    instance = 0

    def add(type_, files, label):
        nonlocal instance
        for f in files:
            instance += 1
            data = f.read_bytes()
            if not (data[:3] == b"ID3" or (len(data) > 1 and data[0] == 0xFF and (data[1] & 0xE0) == 0xE0)):
                print(f"Warning: {f.name} does not look like an MP3 file")
            entries.append((type_, GROUP, instance, data))
            lines.append(f"{instance:08X}\t{f.name}")
        counts[label] = len(files)

    add(TYPE_SONG, songs, "songs")
    for type_, name, label in CLIP_KINDS:
        sub = subfolder(folder, name)
        add(type_, mp3_files(sub) if sub else [], label)
    entries.append((TYPE_SONG_LIST, GROUP, 0, ("\n".join(lines) + "\n").encode("utf-8")))
    entries.append((TYPE_STATION_NAME, GROUP, 0, station.encode("utf-8")))

    logo = find_logo(folder)
    if logo:
        entries.append((TYPE_LOGO, GROUP, 0, logo.read_bytes()))

    out_dir = args.out / station
    out_dir.mkdir(parents=True, exist_ok=True)
    out = out_dir / f"{station}.sc4radio"
    write_dbpf(out, entries)
    size = out.stat().st_size
    parts = ", ".join(f"{n} {label}" for label, n in counts.items())
    print(f"{out}: {parts}{', logo ' + logo.name if logo else ''}, {size / 1048576:.1f} MB")
    print(f"Copy the folder {out_dir} into a folder of Documents\\SimCity 4\\Plugins (e.g. 075-my-plugins).")


if __name__ == "__main__":
    main()
