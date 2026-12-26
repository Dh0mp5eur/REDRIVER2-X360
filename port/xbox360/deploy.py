#!/usr/bin/env python3
"""Copy the game to the console over FTP, then check sizes.

Usage: XBOX_HOST=<ip> XBOX_USER=<user> XBOX_PASS=<password> XBOX_DIR=<folder on the console>
       port/xbox360/deploy.py [new] [discs IMAGE1 IMAGE2 | log | art omni360|aurora|both]

discs   default.xex, the repository's own game files and your two disc images (.bin or .cue, one
        language, any order), which become disc1.bin and disc2.bin on the console: it makes the game's
        files from them at the first start, then deletes them. On the PC they are only read.
nothing default.xex and the game folder made by prepare.py: XBOX_RUN, ../game/run by default.
log     print default.log.
art     Driver 2's pictures for these dashboards, downloaded from LaunchBox: see artwork.py. Needs Pillow,
        not XBOX_DIR. The pictures they replace are first copied to ../artworks/backup (ARTWORK_DIR to
        change ../artworks). The dashboards are looked for; OMNI360_DIR and AURORA_DIR give their folders.
new     create XBOX_DIR if the console lacks it.

Only missing files and files of another size are sent, so a copy that was cut off goes on with the
same command; default.xex is always sent, last.
"""
import ftplib
import os
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
XEX = REPO / "build-xbox360" / "default.xex"
BLOCK = 256 * 1024


def fail(message):
    sys.exit(str(message))


def folder_files(folder):
    return {p.relative_to(folder).as_posix(): p for p in folder.rglob("*") if p.is_file() and p.suffix != ".log"}


def disc_files(paths):
    """The first start's files, once the images are known to be right."""
    sys.path.insert(0, str(REPO / "port" / "tools"))
    sys.dont_write_bytecode = True
    import prepare
    discs = {}
    try:
        for path in paths:
            prepare.add(discs, Path(path))
    except (prepare.Failure, OSError) as e:
        fail(f"{e}\nNothing was sent.")
    for number in (1, 2):
        if number not in discs:
            other = f"the {discs[3 - number][0]} disc {number}" if discs else "both discs"
            fail(f"Missing: {other}. Give the images of your two discs.\nNothing was sent.")
    data = REPO / "data"
    local = {"DRIVER2/" + p: src for p, src in folder_files(data / "DRIVER2").items()
             if discs[1][0] == "English" or not p.endswith(".SBN")}  # the voice subtitles are English
    local["config.ini"] = data / "config.ini"
    for number in (1, 2):
        local[f"disc{number}.bin"] = discs[number][1]
    return local


def art(which):
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.dont_write_bytecode = True
    import artwork
    try:
        return artwork.main(which, lambda: Console(game=False).ftp,
                            Path(os.environ.get("ARTWORK_DIR", REPO.parent / "artworks")))
    except (artwork.Failure, *ftplib.all_errors) as e:
        fail(e)


class Console:
    def __init__(self, game=True):
        needed = ("XBOX_HOST", "XBOX_USER", "XBOX_PASS") + (("XBOX_DIR",) if game else ())
        missing = [v for v in needed if not os.environ.get(v)]
        if missing:
            fail("set " + ", ".join(missing) + " (see the top of this script)")
        self.base = os.environ["XBOX_DIR"].rstrip("/") if game else ""
        self.ftp = ftplib.FTP(os.environ["XBOX_HOST"], os.environ["XBOX_USER"], os.environ["XBOX_PASS"], timeout=60)

    def cwd(self, folder=""):
        """False when there is no such folder."""
        try:
            self.ftp.cwd(self.base + ("/" + folder if folder else ""))
            return True
        except ftplib.error_perm:
            return False

    def enter(self, folder):
        self.ftp.cwd("/")
        for part in (self.base + "/" + folder).split("/"):
            if not part:
                continue
            try:
                self.ftp.cwd(part)
            except ftplib.error_perm:
                self.ftp.mkd(part)
                self.ftp.cwd(part)

    def sizes(self, folders):
        """Of the files in these folders of the game's."""
        sizes = {}
        for d in folders:
            if not self.cwd(d):
                continue
            lines = []
            self.ftp.retrlines("LIST", lines.append)
            for line in lines:
                if not line.startswith("d"):
                    field = line.split(None, 8)
                    sizes[d + "/" + field[8] if d else field[8]] = int(field[4])
        return sizes

    def send(self, path, source):
        self.enter(os.path.dirname(path))
        total, sent, shown, start = source.stat().st_size, 0, 0, time.time()

        def progress(block):
            nonlocal sent, shown
            sent += len(block)
            if total > 50 << 20 and (sent - shown >= total / 20 or sent == total):
                shown = sent
                print(f"  {path}: {sent * 100 // total} %, {sent / (time.time() - start) / 1e6:.1f} MB/s", flush=True)

        with open(source, "rb") as f:
            self.ftp.storbinary("STOR " + os.path.basename(path), f, BLOCK, progress)


def main():
    args = sys.argv[1:]
    new = args[:1] == ["new"]
    if new:
        args = args[1:]
    if args[:1] == ["art"]:
        if new or len(args) != 2 or args[1] not in ("omni360", "aurora", "both"):
            fail("art takes one word: deploy.py art omni360|aurora|both")
        return art(args[1])
    if args == ["log"]:
        console = Console()
        if not console.cwd():
            fail(f"no {console.base} on the console: check XBOX_DIR")
        console.ftp.retrbinary("RETR default.log", sys.stdout.buffer.write)
        return 0
    discs = args[:1] == ["discs"]
    if discs:
        if len(args) != 3:
            fail("discs takes the images of your two discs: deploy.py [new] discs IMAGE1 IMAGE2")
        local = disc_files(args[1:])
    elif args:
        fail(__doc__)
    else:
        local = folder_files(Path(os.environ.get("XBOX_RUN", REPO.parent / "game" / "run")))
        if not any(p.startswith("DRIVER2/") for p in local):
            fail('no game folder to send: run port/tools/prepare.py first, or use "discs"')
    if not XEX.is_file():
        fail(f"no {XEX}: run port/xbox360/build.sh first")
    local["default.xex"] = XEX

    console = Console()
    if not new and not console.cwd():
        fail(f'no {console.base} on the console: check XBOX_DIR, or "deploy.py new" to create it')
    folders = sorted({os.path.dirname(p) for p in local})
    there = console.sizes(folders)
    if discs:
        # Files made already, or being made: another copy of the discs would be of no use, or in the way.
        if "CHICAGO.LEV" in (os.path.basename(p) for p in console.sizes(["DRIVER2/LEVELS"])) and \
                "DRIVER2/prepare.tmp" not in console.sizes(["DRIVER2"]):
            fail(f"{console.base} has the game's files already: the discs are no longer needed there.\nNothing was sent.")
        if "config.ini" in there:  # the player's settings
            del local["config.ini"]

    def wrong(sizes):
        return [p for p, source in local.items() if sizes.get(p) != source.stat().st_size]

    todo = sorted(set(wrong(there)) - {"default.xex"}) + ["default.xex"]
    size = sum(local[p].stat().st_size for p in todo)
    print(f"sending {len(todo)} of {len(local)} files, {size / 1e6:.0f} MB, to {console.base}", flush=True)
    start = time.time()
    for path in todo:
        console.send(path, local[path])
    left = wrong(console.sizes(folders))
    print(f"sent in {time.time() - start:.0f} s; missing or wrong size: {len(left)} {left[:10]}")
    if discs and not left:
        print("Start the game on the console: it makes its files from the two discs, once, then deletes them.\n"
              "It needs about 1 GB free besides them.")
    return 1 if left else 0


if __name__ == "__main__":
    sys.exit(main())
