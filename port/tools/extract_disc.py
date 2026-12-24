#!/usr/bin/env python3
"""Extract the data files of a raw PS1 image (MODE2/2352) into a new folder.

Movies (.STR) keep their sectors less sync and header, 2336 bytes each: the port plays
them as they are (port/video). XA audio is only listed: see extract_xa.py.
Usage: python3 -I extract_disc.py IMAGE.bin OUTDIR [movies]
movies: nothing but them.
"""
import os
import re
import struct
import sys

SECTOR = 2352


def main(image, outdir, only=None):
    with open(image, "rb") as f:
        def raw(lba):
            f.seek(lba * SECTOR)
            s = f.read(SECTOR)
            if len(s) != SECTOR:
                raise SystemExit(f"short read at sector {lba}")
            return s

        def data(lba, size):
            return b"".join(raw(lba + i)[24:2072] for i in range((size + 2047) // 2048))[:size]

        pvd = data(16, 2048)
        if pvd[1:6] != b"CD001":
            raise SystemExit("not a MODE2/2352 ISO9660 image")
        root = pvd[156:190]
        count = skipped = 0
        stack = [(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "")]
        while stack:
            lba, size, prefix = stack.pop()
            d = data(lba, size)
            pos = 0
            while pos < len(d):
                length = d[pos]
                if not length:  # records never cross a sector
                    pos = (pos // 2048 + 1) * 2048
                    continue
                rec = d[pos:pos + length]
                pos += length
                name = rec[33:33 + rec[32]]
                if name in (b"\x00", b"\x01"):
                    continue
                name = name.decode("ascii").split(";")[0]
                if not re.fullmatch(r"[A-Za-z0-9_.\[\]-]+", name) or name in (".", ".."):
                    raise SystemExit(f"unexpected file name {name!r}")
                flba, fsize = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
                path = prefix + name
                if rec[25] & 2:
                    os.makedirs(os.path.join(outdir, path), exist_ok=True)
                    stack.append((flba, fsize, path + "/"))
                elif name.endswith(".STR"):
                    with open(os.path.join(outdir, path), "wb") as out:
                        for i in range((fsize + 2047) // 2048):
                            out.write(raw(flba + i)[16:])
                    count += 1
                elif only:
                    continue
                elif any(raw(flba + i)[18] & 0x20 for i in range((fsize + 2047) // 2048)):
                    print(f"skipped (XA): {path}")
                    skipped += 1
                else:
                    with open(os.path.join(outdir, path), "wb") as out:
                        out.write(data(flba, fsize))
                    count += 1
        print(f"{count} files extracted, {skipped} skipped")


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ["movies"]):
        raise SystemExit(__doc__)
    os.makedirs(sys.argv[2], exist_ok=False)
    main(*sys.argv[1:])
