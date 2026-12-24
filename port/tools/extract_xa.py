#!/usr/bin/env python3
"""Decode the cutscenes' voices (DRIVER2/XA/XABNK0n.XA) of a raw PS1 image to the
files the game opens: XABNK0n.XA[channel].wav, 37.8 kHz stereo.

The game's own names; no jPSXdec needed. About a minute a disc.
Usage: python3 -I extract_xa.py IMAGE.bin OUTDIR
"""
import array
import os
import struct
import sys

SECTOR = 2352
K0 = (0, 60, 115, 98, 122)
K1 = (0, 0, -52, -55, -60)
# Bytes 4 to 11 of a sound group give the parameters of its 8 units.
SIGNED = [n - 16 if n > 7 else n for n in range(16)]


def files(f, lba, size, prefix=""):
    def data(lba, size):
        out = b""
        for i in range((size + 2047) // 2048):
            f.seek((lba + i) * SECTOR + 24)
            out += f.read(2048)
        return out[:size]
    d, pos = data(lba, size), 0
    while pos < len(d):
        n = d[pos]
        if not n:
            pos = (pos // 2048 + 1) * 2048
            continue
        rec, pos = d[pos:pos + n], pos + n
        name = rec[33:33 + rec[32]]
        if name in (b"\x00", b"\x01"):
            continue
        name = prefix + name.decode("ascii").split(";")[0]
        flba, fsize = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0]
        if rec[25] & 2:
            yield from files(f, flba, fsize, name + "/")
        else:
            yield name, flba, fsize


def decode(sectors):
    """4-bit stereo sectors to 16-bit samples, left and right in turn."""
    out = array.array("h")
    old, older = [0, 0], [0, 0]
    for s in sectors:
        for g in range(18):
            group = s[24 + g * 128:24 + (g + 1) * 128]
            for unit in range(0, 8, 2):
                pair = []
                for c in (0, 1):
                    param = group[4 + unit + c]
                    shift, k = param & 15, min(param >> 4 & 15, 4)
                    k0, k1, a, b, samples = K0[k], K1[k], old[c], older[c], []
                    for byte in group[16 + unit // 2::4]:
                        v = (SIGNED[byte >> 4 if c else byte & 15] * 4096 >> shift) + (a * k0 >> 6) + (b * k1 >> 6)
                        v = 32767 if v > 32767 else -32768 if v < -32768 else v
                        a, b = v, a
                        samples.append(v)
                    old[c], older[c] = a, b
                    pair.append(samples)
                for lr in zip(*pair):
                    out.extend(lr)
    return out


def main(image, outdir):
    with open(image, "rb") as f:
        f.seek(16 * SECTOR + 24)
        pvd = f.read(2048)
        if pvd[1:6] != b"CD001":
            raise SystemExit("not a MODE2/2352 ISO9660 image")
        for name, lba, size in files(f, *struct.unpack_from("<I4xI", pvd, 158)):
            base = name.split("/")[-1]
            if not (len(base) == 10 and base.startswith("XABNK0") and base.endswith(".XA")):
                continue
            channels = {}
            f.seek(lba * SECTOR)
            for _ in range((size + 2047) // 2048):
                s = f.read(SECTOR)
                if s[18] & 4:  # audio
                    if s[19] != 1:
                        raise SystemExit(f"{base}: coding {s[19]:#x}, expected 37.8 kHz 4-bit stereo")
                    channels.setdefault(s[17], []).append(s)
            for channel, sectors in sorted(channels.items()):
                pcm = decode(sectors)
                if sys.byteorder == "big":
                    pcm.byteswap()
                pcm = pcm.tobytes()
                path = os.path.join(outdir, f"{base}[{channel}].wav")
                with open(path, "wb") as out:
                    out.write(struct.pack("<4sI8sIHHIIHH4sI", b"RIFF", len(pcm) + 36, b"WAVEfmt ", 16,
                                          1, 2, 37800, 151200, 4, 16, b"data", len(pcm)) + pcm)
                print(f"{path}: {len(pcm) / 151200:.1f} s")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    os.makedirs(sys.argv[2], exist_ok=False)
    main(*sys.argv[1:])
