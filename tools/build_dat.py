"""Packs the UI scripts into SC4RadioStation.dat (DBPF 1.0, index 7.0, uncompressed).

Run: python tools/build_dat.py
"""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# (type, group, instance, file) - keep in sync with src/RadioDialog.cpp and src/RadioIcon.cpp
RESOURCES = [
    (0x00000000, 0x96A006B0, 0x5AD10C60, ROOT / "ui" / "RadioStation.ui"),   # dialog script
    (0x00000000, 0x96A006B0, 0x5AD10C70, ROOT / "ui" / "RadioIcon.ui"),      # button script
    (0x856DDBAC, 0x46A006B0, 0x5AD10C72, ROOT / "ui" / "RadioIcon.png"),     # button image (4 frames)
    (0x856DDBAC, 0x46A006B0, 0x5AD10C73, ROOT / "ui" / "RadioButton.png"),   # dialog buttons (4 frames)
]


# The plugin's own texts (LTEXT, type 0x2026960B). English is in TEXT_GROUP, a
# translation in TEXT_GROUP + language ID, as the game's localized string
# loader expects. Keep in sync with src/Localization.h.
LTEXT_TYPE = 0x2026960B
TEXT_GROUP = 0x5AD10C80
LANGUAGES = {"en": 0, "de": 4, "it": 5}  # offset from TEXT_GROUP: 0 = default (English), German = 4, Italian = 5
# German by Andreas Roth.
TEXTS = {
    1: {"en": "Station", "de": "Sender", "it": "Stazione"},
    2: {"en": "< Station", "de": "< Sender", "it": "< Stazione"},
    3: {"en": "Station >", "de": "Sender >", "it": "Stazione >"},
    4: {"en": "Skip Song", "de": "Überspringen", "it": "Salta brano"},
    5: {"en": "Now playing:", "de": "Derzeit abgespielt:", "it": "In onda:"},
    6: {"en": "Automatic (game default)", "de": "Automatisch (Standard)", "it": "Automatica (come nel gioco)"},
    7: {"en": "Radio Station|Choose the radio station and set the music and sound volumes.",
        "de": "Radiosender|Wähle den Radiosender aus und stelle die Musik- und Sound-Lautstärke ein.",
        "it": "Stazione radio|Scegli la stazione radio e regola il volume della musica e degli effetti sonori."},
    8: {"en": "-", "de": "-", "it": "-"},
}


def ltext(text):
    # LTEXT: character count, 0x1000 (UTF-16), UTF-16LE characters
    return struct.pack("<HH", len(text), 0x1000) + text.encode("utf-16-le")


def resources():
    for type_, group, instance, file in RESOURCES:
        yield type_, group, instance, file.read_bytes()
    for instance, texts in TEXTS.items():
        for lang, offset in LANGUAGES.items():
            yield LTEXT_TYPE, TEXT_GROUP + offset, instance, ltext(texts[lang])


def build(path):
    header_size = 96
    body = bytearray()
    index = bytearray()
    count = 0
    for type_, group, instance, data in resources():
        count += 1
        index += struct.pack("<IIIII", type_, group, instance, header_size + len(body), len(data))
        body += data
    header = bytearray(header_size)
    header[0:4] = b"DBPF"
    struct.pack_into("<II", header, 0x04, 1, 0)                      # file version 1.0
    struct.pack_into("<IIIII", header, 0x20, 7, count, header_size + len(body), len(index), 0)
    path.write_bytes(bytes(header) + bytes(body) + bytes(index))
    print("wrote", path, count, "resource(s)")


if __name__ == "__main__":
    build(ROOT / "SC4RadioStation.dat")
