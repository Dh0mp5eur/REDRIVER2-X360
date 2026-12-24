#!/usr/bin/env python3
"""Usage: ppm2png.py FILE.ppm. Writes FILE.png beside it (no package needed)."""
import struct
import sys
import zlib

path = sys.argv[1]
with open(path, "rb") as f:
    assert f.readline() == b"P6\n"
    width, height = map(int, f.readline().split())
    f.readline()
    data = f.read()


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


rows = b"".join(b"\0" + data[y * width * 3:(y + 1) * width * 3] for y in range(height))
with open(path[:-4] + ".png", "wb") as f:
    f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))
