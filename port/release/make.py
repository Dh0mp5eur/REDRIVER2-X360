#!/usr/bin/env python3
"""Make a release's two archives from the last build: port/release/make.py v0.9

../release/REDRIVER2-X360-<version>.zip            README.txt, licenses/, Driver2/ (default.xex, config.ini, DRIVER2/)
../release/REDRIVER2-X360-<version>-source.tar.gz  the same commit with PsyCross, which GitHub's own archives lack

Everything but default.xex comes from the commit, so nothing of the discs can get in. Publishes nothing.
"""
import hashlib
import io
import os
import re
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DEPS = Path(os.environ.get("DEPS", REPO.parent / "deps"))
OUT = REPO.parent / "release"
PSYCROSS = "src_rebuild/PsyCross"
XEX_OPTIONS = ["--title-id", "0x52443201", "--title-name", "REDRIVER2"]  # as in port/xbox360/CMakeLists.txt
NEWLIB = "toolchain-work/src/newlib-4.6.0.20260123/COPYING.NEWLIB"


def git(*args, at=REPO):
    return subprocess.run(["git", "-C", str(at), *args], check=True, stdout=subprocess.PIPE).stdout


def executable():
    """default.xex, less the building PC's folders, which the C library's messages hold."""
    elf = (REPO / "build-xbox360/default").read_bytes()
    folder = str(DEPS.resolve()).encode()
    clean = OUT / "default"
    clean.write_bytes(elf.replace(folder, b"/deps".ljust(len(folder), b"/")))
    xex = OUT / "default.xex"
    subprocess.run([sys.executable, str(DEPS / "xsdk/tools/elf2xex.py"), *XEX_OPTIONS, str(clean), str(xex)],
                   check=True, stdout=subprocess.DEVNULL)
    data = xex.read_bytes()
    clean.unlink()
    xex.unlink()
    if str(Path.home()).encode() in data:
        sys.exit("default.xex still holds a path of this PC")
    return data


def main():
    if len(sys.argv) != 2 or not re.fullmatch(r"v\d+(\.\d+)+", sys.argv[1]):
        sys.exit(__doc__)
    version = sys.argv[1]
    if git("status", "--porcelain", "--untracked-files=no"):
        sys.exit("commit the changes first: the archives are made from the last commit")
    built = (REPO / "build-xbox360/default.xex").stat().st_mtime
    code = [f for f in git("ls-files", "-z", "port", "src_rebuild").decode().split("\0")
            if re.search(r"\.(c|cpp|h|cmake|txt|frag|vert)$", f, re.I) and "/release/" not in f and "/tests/" not in f]
    late = [f for f in code if (REPO / f).stat().st_mtime > built]
    if late:
        sys.exit("run port/xbox360/build.sh first, newer than default.xex: " + ", ".join(late[:5]))
    commit = git("rev-parse", "--short=8", "HEAD").decode().strip()
    OUT.mkdir(exist_ok=True)

    text = (REPO / "port/release/README.txt").read_text(encoding="utf-8")
    text = text.replace("@VERSION@", version).replace("@COMMIT@", commit)
    files = {"README.txt": ("\ufeff" + text.replace("\n", "\r\n")).encode()}  # for Windows's Notepad
    licenses = {
        "GPL-3.0 (port, default.xex).txt": REPO / "port/LICENSE",
        "REDRIVER2 (MIT).txt": REPO / "LICENSE",
        "PsyCross (MIT).txt": REPO / PSYCROSS / "LICENSE",
        "ini by rxi (MIT).txt": REPO / "src_rebuild/utils/ini.c",
        "xSDK (MIT).txt": DEPS / "xsdk/LICENSE",
        "xSDK third-party notices (libxenon, Xenia).txt": DEPS / "xsdk/THIRD_PARTY_NOTICES.md",
        "vulkan4xenon (MIT).txt": DEPS / "vulkan4xenon/LICENSE",
        "vulkan4xenon third-party notices.txt": DEPS / "vulkan4xenon/THIRD_PARTY_NOTICES.md",
        "Newlib.txt": DEPS / NEWLIB,
    }
    for name, path in licenses.items():
        data = path.read_bytes()
        if path.suffix == ".c":  # its notice alone
            data = data[:data.index(b"*/") + 2] + b"\n"
        files["licenses/" + name] = data
    files["Driver2/default.xex"] = executable()
    with tarfile.open(fileobj=io.BytesIO(git("archive", "HEAD", "data/DRIVER2", "data/config.ini"))) as tar:
        for member in tar:
            if member.isfile():
                files["Driver2/" + member.name.removeprefix("data/")] = tar.extractfile(member).read()

    date = tuple(int(n) for n in git("log", "-1", "--format=%cd", "--date=format:%Y %m %d %H %M %S").split())
    package = OUT / f"REDRIVER2-X360-{version}.zip"
    with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in sorted(files):
            info = zipfile.ZipInfo(name, date)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, files[name])

    top = f"REDRIVER2-X360-{version}/"
    source = OUT / f"REDRIVER2-X360-{version}-source.tar.gz"
    pinned = git("rev-parse", "HEAD:" + PSYCROSS).decode().strip()
    with tarfile.open(source, "w:gz") as out:
        for data in (git("archive", "--prefix=" + top, "HEAD"),
                     git("archive", f"--prefix={top}{PSYCROSS}/", pinned, at=REPO / PSYCROSS)):
            with tarfile.open(fileobj=io.BytesIO(data)) as tar:
                for member in tar:
                    out.addfile(member, tar.extractfile(member) if member.isfile() else None)

    print(f"{version}, commit {commit}, default.xex sha256 {hashlib.sha256(files['Driver2/default.xex']).hexdigest()}")
    for path in (package, source):
        print(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}  {path.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
