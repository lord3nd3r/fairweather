"""Rebuild a deterministic synthetic Archive II sweep for desktop and Android."""
import bz2
from pathlib import Path
from struct import pack, pack_into

records = bytearray()
for i in range(720):
    radial = bytearray(48)
    radial[:4] = b"KEVX"
    pack_into(">f", radial, 12, (i + .5) / 2)
    radial[20] = radial[22] = 1
    pack_into(">H", radial, 30, 4)
    for j, name in enumerate((b"DREF", b"DVEL", b"DRHO", b"DZDR")):
        pack_into(">I", radial, 32 + j * 4, len(radial))
        block = bytearray(28)
        block[:4] = name
        pack_into(">HhH", block, 8, 48, 0, 250)
        block[19] = 8
        pack_into(">ff", block, 20, (2, 2, 140, 16)[j], (66, 100, 0, 112)[j])
        radial.extend(block + bytes([126]) * 48)
    header = bytearray(28)
    pack_into(">HBB", header, 12, 8 + len(radial) // 2, 0, 31)
    records.extend(header + radial)
chunk = bz2.compress(records)
Path(__file__).with_name("data").joinpath("scan.bin").write_bytes(
    b"AR2V0006" + bytes(12) + b"KEVX" + pack(">I", len(chunk)) + chunk)
