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
]


def build(path):
    header_size = 96
    body = bytearray()
    index = bytearray()
    for type_, group, instance, file in RESOURCES:
        data = file.read_bytes()
        index += struct.pack("<IIIII", type_, group, instance, header_size + len(body), len(data))
        body += data
    header = bytearray(header_size)
    header[0:4] = b"DBPF"
    struct.pack_into("<II", header, 0x04, 1, 0)                      # file version 1.0
    struct.pack_into("<IIIII", header, 0x20, 7, len(RESOURCES), header_size + len(body), len(index), 0)
    path.write_bytes(bytes(header) + bytes(body) + bytes(index))
    print("wrote", path, len(RESOURCES), "resource(s)")


if __name__ == "__main__":
    build(ROOT / "SC4RadioStation.dat")
