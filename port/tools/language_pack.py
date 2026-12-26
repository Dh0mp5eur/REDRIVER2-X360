#!/usr/bin/env python3
"""Add another language's files to the game: DRIVER2/FR and its FILES.TXT.

Only what differs from the game's own is copied: movies, subtitles, voices, missions,
pictures with text, and the menus (DATA/SCRS.BIN). The game takes them when the console is in that language
(utils/fs.cpp). Left out: the PS1's programs.
Usage: python3 -I language_pack.py DRIVER2 FR DISC1 DISC2 VOICES
DISC1, DISC2: made by extract_disc.py; VOICES: by extract_xa.py. The discs have no
subtitles for these voices: their .SBN names are listed with no file, so that the game
shows none rather than the English ones.
"""
import filecmp
import os
import shutil
import sys

SKIPPED = (".BIN", ".LNG")
MENUS = "DATA/SCRS.BIN"	# data, not a program


def main(game, language, disc1, disc2, voices):
    out = os.path.join(game, language)
    names, size = set(), 0
    sources = [(os.path.join(d, "DRIVER2"), "") for d in (disc1, disc2)] + [(voices, "XA")]
    for top, prefix in sources:
        for folder, _, files in os.walk(top):
            for f in files:
                source = os.path.join(folder, f)
                name = os.path.normpath(os.path.join(prefix, os.path.relpath(source, top)))
                name = name.replace(os.sep, "/")  # as the game reads FILES.TXT, on Windows too
                if (f.endswith(SKIPPED) and name != MENUS) or name in names:
                    continue
                if not os.path.exists(os.path.join(game, name)):
                    print("not in the game, left out:", name)
                    continue
                if filecmp.cmp(source, os.path.join(game, name), False):
                    continue
                to = os.path.join(out, name)
                os.makedirs(os.path.dirname(to), exist_ok=True)
                shutil.copyfile(source, to)
                names.add(name)
                size += os.path.getsize(to)
    names |= {n[:-4] + ".SBN" for n in names if n.startswith("XA/") and n.endswith(".wav")}
    with open(os.path.join(out, "FILES.TXT"), "w", newline="\n") as f:
        f.write("".join(n + "\n" for n in sorted(names)))
    print(f"{len(names)} files, {size >> 20} MB")


if __name__ == "__main__":
    if len(sys.argv) != 6:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
