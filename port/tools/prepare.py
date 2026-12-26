#!/usr/bin/env python3
"""Make the game's files from your own Driver 2 discs: one command.

Usage: python3 -I prepare.py [--out FOLDER] [IMAGE or FOLDER ...]
IMAGE: a raw .bin or its .cue; a FOLDER stands for every .bin in it. Give the two
discs of one version, European (English, French, German, Italian, Spanish) or
American, in any order. With none, Windows asks for
them one after the other. The images are only read.

FOLDER receives DRIVER2/ and config.ini, to be copied beside default.xex.

The file dialog and the .cue reading come from ctr360 (tools/xsdk/convert.py, GPL-3.0).
"""
import argparse
import contextlib
import ctypes
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))  # -I leaves it out
import extract_disc  # noqa: E402
import extract_xa  # noqa: E402

# Beside the tool in a package, the repository's data/ in the sources.
PACKAGED = (HERE / "data").is_dir()
DATA = HERE / "data" if PACKAGED else HERE.parents[1] / "data"
OUT = HERE.parent / "Driver2" if PACKAGED else HERE.parents[1].parent / "game" / "run"

SECTOR = 2352
NEED = 1500  # MB
SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
COMPRESSED = {".chd", ".pbp", ".ecm", ".cso", ".7z", ".zip", ".rar"}
DISCS = {"SLES_029.93": ("English", 1), "SLES_129.93": ("English", 2),
         "SLES_029.94": ("French", 1), "SLES_129.94": ("French", 2),
         "SLES_029.95": ("German", 1), "SLES_129.95": ("German", 2),
         "SLES_029.96": ("Italian", 1), "SLES_129.96": ("Italian", 2),
         "SLES_029.97": ("Spanish", 1), "SLES_129.97": ("Spanish", 2),
         "SLUS_011.61": ("American", 1), "SLUS_013.18": ("American", 2)}

ENGLISH_VOICES = ("English", "American")  # the repository's voice subtitles are English


class Failure(Exception):
    pass


def resolve_cue(cue):
    """The data track's .bin named by a cue sheet."""
    lines = cue.read_text(errors="replace").splitlines()
    files = [line.strip()[5:].strip() for line in lines if line.strip().upper().startswith("FILE ")]
    tracks = [line.split()[2:3] for line in lines if line.strip().upper().startswith("TRACK ")]
    if not files or not tracks or tracks[0] != ["MODE2/2352"]:
        raise Failure("%s: not the cue sheet of a PlayStation disc." % cue.name)
    entry = files[0]
    name = entry[1:entry.index('"', 1)] if entry.startswith('"') else entry.rsplit(" ", 1)[0]
    disc = cue.parent / name
    if not disc.is_file():
        raise Failure('%s refers to "%s", which is not beside it.' % (cue.name, name))
    return disc


def identify(image):
    """(version, disc number, .bin) of an image, or Failure saying why not."""
    if not image.is_file():
        raise Failure("%s does not exist." % image)
    if image.suffix.lower() in COMPRESSED:
        raise Failure("%s: compressed images cannot be read. Extract it to .bin/.cue first." % image.name)
    if image.suffix.lower() == ".cue":
        image = resolve_cue(image)
    with open(image, "rb") as f:
        def data(lba, count=1):
            out = b""
            for i in range(count):
                f.seek((lba + i) * SECTOR + 24)
                out += f.read(2048)
            return out

        if f.read(len(SYNC)) != SYNC:
            raise Failure("%s: not a raw image with 2352-byte sectors (.bin). .iso files cannot be used." % image.name)
        volume = data(16)
        if volume[1:6] == b"CD001" and int.from_bytes(volume[80:84], "little") * SECTOR > image.stat().st_size:
            raise Failure("%s is incomplete: %d MB instead of %d." % (
                image.name, image.stat().st_size >> 20, int.from_bytes(volume[80:84], "little") * SECTOR >> 20))
        if image.stat().st_size % SECTOR:
            raise Failure("%s: not a raw image with 2352-byte sectors (.bin)." % image.name)
        root = volume[156:190]
        boot = b""
        if len(root) == 34:
            lba, size = int.from_bytes(root[2:6], "little"), int.from_bytes(root[10:14], "little")
            records = data(lba, min((size + 2047) // 2048, 16))
            pos = records.find(b"SYSTEM.CNF;1") - 33
            if pos >= 0:
                boot = data(int.from_bytes(records[pos + 2:pos + 6], "little"))
    found = re.search(rb"[A-Z]{4}_\d{3}\.\d{2}", boot.upper())
    serial = found.group().decode() if found else None
    if serial not in DISCS:
        raise Failure("%s: not a Driver 2 disc that this port can use%s.\nSupported: %s." % (
            image.name, " (it is %s)" % serial if serial else "", ", ".join(DISCS)))
    return (*DISCS[serial], image)


def add(discs, path):
    """Note an image in discs, {number: (version, .bin)}: one version, each disc once."""
    version, number, image = identify(path)
    for other, (name, old) in discs.items():
        if name != version:
            raise Failure("%s is the %s disc %d, but %s is %s: both discs must be of the same version." % (
                image.name, version, number, old.name, name))
        if other == number and old.resolve() != image.resolve():
            raise Failure("%s is the disc %d too, like %s." % (image.name, number, old.name))
    discs[number] = (version, image)
    print("%s disc %d: %s" % (version, number, image.name))


def browse(title):
    """The standard Windows open dialog (from ctr360); None when cancelled."""
    from ctypes import wintypes

    class OPENFILENAMEW(ctypes.Structure):
        _fields_ = [("lStructSize", wintypes.DWORD), ("hwndOwner", wintypes.HWND),
                    ("hInstance", wintypes.HINSTANCE), ("lpstrFilter", ctypes.c_void_p),
                    ("lpstrCustomFilter", ctypes.c_void_p), ("nMaxCustFilter", wintypes.DWORD),
                    ("nFilterIndex", wintypes.DWORD), ("lpstrFile", ctypes.c_void_p),
                    ("nMaxFile", wintypes.DWORD), ("lpstrFileTitle", ctypes.c_void_p),
                    ("nMaxFileTitle", wintypes.DWORD), ("lpstrInitialDir", ctypes.c_void_p),
                    ("lpstrTitle", ctypes.c_void_p), ("Flags", wintypes.DWORD),
                    ("nFileOffset", wintypes.WORD), ("nFileExtension", wintypes.WORD),
                    ("lpstrDefExt", ctypes.c_void_p), ("lCustData", wintypes.LPARAM),
                    ("lpfnHook", ctypes.c_void_p), ("lpTemplateName", ctypes.c_void_p),
                    ("pvReserved", ctypes.c_void_p), ("dwReserved", wintypes.DWORD),
                    ("FlagsEx", wintypes.DWORD)]

    def wide(text):
        # Built per character so the filter's embedded NULs survive.
        return (ctypes.c_wchar * len(text))(*text)

    with contextlib.suppress(Exception):
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    ctypes.windll.ole32.CoInitializeEx(None, 2)
    filters = wide("Disc images (*.cue, *.bin)\0*.cue;*.bin\0All files (*.*)\0*.*\0\0")
    title = wide(title + "\0")
    name = ctypes.create_unicode_buffer(32768)
    dialog = OPENFILENAMEW()
    dialog.lStructSize = ctypes.sizeof(dialog)
    dialog.lpstrFilter = ctypes.addressof(filters)
    dialog.nFilterIndex = 1
    dialog.lpstrFile = ctypes.addressof(name)
    dialog.nMaxFile = len(name)
    dialog.lpstrTitle = ctypes.addressof(title)
    # FILEMUSTEXIST | PATHMUSTEXIST | HIDEREADONLY | NOCHANGEDIR | EXPLORER | DONTADDTORECENT
    dialog.Flags = 0x1000 | 0x800 | 0x4 | 0x8 | 0x80000 | 0x2000000
    open_dialog = ctypes.windll.comdlg32.GetOpenFileNameW
    open_dialog.argtypes = [ctypes.POINTER(OPENFILENAMEW)]
    if open_dialog(ctypes.byref(dialog)):
        return Path(name.value)
    if ctypes.windll.comdlg32.CommDlgExtendedError():
        raise Failure("The file window could not open. Drop the images onto prepare.bat instead.")
    return None


def choose(discs):
    """Ask for the two discs, in any order; a wrong file is explained and asked again."""
    title = "Driver 2: choose the first of your two discs"
    print("Choose the images of your two discs, one after the other.")
    while len(discs) < 2:
        path = browse(title)
        if path is None:
            raise Failure("Cancelled: nothing was made.")
        try:
            before = len(discs)
            add(discs, path)
            if len(discs) == before:
                print("That one is already chosen.")
        except Failure as e:
            print(e)
        if discs:
            (number, (version, _)), = list(discs.items())[:1]
            title = "Driver 2: now choose the %s disc %d" % (version, 3 - number)


def merge(source, target):
    """Move a folder's files into another, over the ones already there."""
    for path in source.rglob("*"):
        if path.is_file():
            to = target / path.relative_to(source)
            to.parent.mkdir(parents=True, exist_ok=True)
            path.replace(to)


def prepare(discs, out):
    if not discs:
        raise Failure("No disc image was given.")
    for number in (1, 2):
        if number not in discs:
            raise Failure("The %s disc %d is missing: both discs are needed." % (discs[3 - number][0], number))
    version = discs[1][0]
    game, partial, work = out / "DRIVER2", out / "DRIVER2.part", out / "prepare.tmp"
    if game.exists():
        raise Failure("%s already exists. Rename or delete it to make it again." % game)
    out.mkdir(parents=True, exist_ok=True)
    for leftover in (partial, work):  # of a run that was stopped
        if leftover.exists():
            shutil.rmtree(leftover)
    if shutil.disk_usage(out).free >> 20 < NEED:
        raise Failure("Not enough free space: about %d MB is needed in %s." % (NEED, out))
    work.mkdir()
    log = work / "prepare.log"
    try:
        with open(log, "w", encoding="utf-8") as messages:
            def run(step, function, *args):
                print(step, flush=True)
                with contextlib.redirect_stdout(messages):
                    function(*args)

            for number in (1, 2):
                folder = work / str(number)
                folder.mkdir()
                run("Extracting disc %d..." % number, extract_disc.main, str(discs[number][1]), str(folder))
                merge(folder / "DRIVER2", partial)
            # Both discs have the same voices.
            voices = work / "voices"
            voices.mkdir()
            run("Decoding the voices...", extract_xa.main, str(discs[1][1]), str(voices))
            merge(voices, partial / "XA")
            shutil.copytree(DATA / "DRIVER2", partial, dirs_exist_ok=True)
            if version not in ENGLISH_VOICES:
                for subtitles in (partial / "XA").glob("*.SBN"):
                    subtitles.unlink()
        partial.replace(game)
    except (SystemExit, Exception) as e:
        # Keep the log, not the gigabytes.
        kept = out / "prepare.log"
        with contextlib.suppress(OSError):
            log.replace(kept)
        shutil.rmtree(partial, ignore_errors=True)
        shutil.rmtree(work, ignore_errors=True)
        raise Failure("It failed: %s\nMessages: %s" % (e, kept)) from None
    except KeyboardInterrupt:
        shutil.rmtree(partial, ignore_errors=True)
        shutil.rmtree(work, ignore_errors=True)
        raise
    shutil.rmtree(work)
    if not (out / "config.ini").exists():  # keep the player's settings
        shutil.copyfile(DATA / "config.ini", out / "config.ini")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("images", nargs="*", type=Path, help=".bin, .cue, or a folder of them")
    ap.add_argument("--out", type=Path, default=OUT, help="default: %(default)s")
    a = ap.parse_args()
    try:
        discs = {}
        for path in a.images:
            if path.is_dir():
                images = sorted(p for p in path.rglob("*") if p.suffix.lower() == ".bin")
                if not images:
                    raise Failure("No .bin image in %s." % path)
                for image in images:
                    add(discs, image)
            else:
                add(discs, path)
        if not a.images:
            if sys.platform != "win32":
                ap.print_help()
                return 1
            choose(discs)
        out = a.out.resolve()
        prepare(discs, out)
    except Failure as e:
        print("\n%s" % e)
        return 1
    except KeyboardInterrupt:
        print("\nCancelled.")
        return 1
    print("\nDone: %s\nCopy what is in it to the folder of default.xex on the console." % out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
