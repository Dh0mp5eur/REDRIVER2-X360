#!/usr/bin/env python3
"""Usage: port/tests/artwork.py. deploy.py art against a made-up console, on this PC (half a minute).

Needs Pillow, and the Internet the first time: the pictures then stay in ../artworks/download.
The .asset files are decoded again by Pillow and compared with the pictures they were made from.
"""
import io
import os
import shutil
import socket
import socketserver
import struct
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
XBOX = REPO / "port" / "xbox360"
sys.path.insert(0, str(XBOX))
sys.dont_write_bytecode = True
import artwork

T = artwork.TITLE
CACHE = Path(os.environ.get("ARTWORK_DIR", REPO.parent / "artworks")) / "download"
failed = []


def check(ok, what, detail=""):
    print(("OK    " if ok else "FAIL  ") + what + ("" if ok else f"\n{detail}"), flush=True)
    if not ok:
        failed.append(what)


class Ftp(socketserver.StreamRequestHandler):
    """What the consoles' servers know, no more; server.root is the console."""
    def handle(self):
        cwd, passive = "/", None
        say = lambda line: self.wfile.write((line + "\r\n").encode())
        disk = lambda path: self.server.root / path.lstrip("/")
        say("220 test")
        while line := self.rfile.readline().decode().strip():
            verb, _, name = line.partition(" ")
            path = os.path.normpath(os.path.join(cwd, name))
            if verb == "USER": say("331 password")
            elif verb == "PASS": say("230 in")
            elif verb == "TYPE": say("200 ok")
            elif verb == "CWD":
                if disk(path).is_dir(): cwd = path; say("250 ok")
                else: say("550 no such folder")
            elif verb == "MKD":
                disk(path).mkdir(); self.server.writes.append(path); say(f'257 "{path}"')
            elif verb == "PASV":
                passive = socket.create_server(("127.0.0.1", 0)); port = passive.getsockname()[1]
                say(f"227 ok (127,0,0,1,{port >> 8},{port & 255})")
            elif verb in ("LIST", "RETR", "STOR"):
                say("150 go")
                data = passive.accept()[0]
                if verb == "LIST":
                    for p in sorted(disk(cwd).iterdir()):
                        data.sendall(f"{'d' if p.is_dir() else '-'}rwxr-xr-x 1 xbox xbox {p.stat().st_size:13} "
                                     f"Dec 26 11:33 {p.name}\r\n".encode())
                elif verb == "RETR": data.sendall(disk(path).read_bytes())
                else:
                    self.server.writes.append(path)
                    disk(path).write_bytes(data.makefile("rb").read())
                data.close(); passive.close(); say("226 done")
            else: say("502 unknown")


class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *args): pass


class Bench:
    """A console with other games' pictures, which must never change."""
    def __init__(self, work, name, files):
        self.work, self.root = work / name / "pc", work / name / "console"
        self.site = work / name / "site"
        shutil.copytree(CACHE, self.site)
        self.others = {"Hdd1/Apps/Aurora/Data/GameData/4D5308AB_00000002/GC4D5308AB.asset": b"other",
                       f"Hdd1/Apps/Aurora/Data/GameData/{T}_00000018/GameAssetInfo.bin": b"info",
                       f"Hdd1/Apps/Aurora/Data/GameData/{T}_00000018/SS{T}.asset": b"screenshots",
                       "Hdd1/Apps/Aurora/Aurora.xex": b"x", "Hdd1/Content/Aurora/a": b"x",
                       "Hdd1/Apps/Omni360/Omni360.xex": b"x", "Hdd1/Apps/Omni360/CustomArt/4D5308AB.bg.jpg": b"other"}
        for path, data in {**self.others, **files}.items():
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_bytes(data)
        self.ftp = socketserver.ThreadingTCPServer(("127.0.0.1", 0), Ftp)
        self.ftp.root, self.ftp.writes = self.root, []
        self.http = ThreadingHTTPServer(("127.0.0.1", 0), lambda *a: Quiet(*a, directory=str(self.site)))
        for server in (self.ftp, self.http):
            server.daemon_threads = True
            threading.Thread(target=server.serve_forever, daemon=True).start()

    def run(self, *args, before="", **env):
        """deploy.py itself, but for the addresses."""
        self.ftp.writes.clear()
        code = (f"import sys, ftplib; sys.path.insert(0, {str(XBOX)!r}); sys.dont_write_bytecode = True\n"
                f"import artwork, deploy; artwork.SITE = 'http://127.0.0.1:{self.http.server_address[1]}/'\n"
                f"ftplib.FTP.port = {self.ftp.server_address[1]}\n{before}\nsys.exit(deploy.main())")
        env = {**{k: v for k, v in os.environ.items() if not k.startswith(("XBOX", "OMNI360", "AURORA"))},
               "XBOX_HOST": "127.0.0.1", "XBOX_USER": "u", "XBOX_PASS": "p", "ARTWORK_DIR": str(self.work), **env}
        done = subprocess.run([sys.executable, "-c", code, *args], env=env, capture_output=True, text=True)
        return done.returncode, done.stdout + done.stderr

    def untouched(self):
        return all((self.root / p).read_bytes() == data for p, data in self.others.items())


def textures(data):
    """Decoded by Pillow, which only needs the bytes back in their PC order and a DDS header."""
    from PIL import Image
    for slot in range(25):
        offset, size = struct.unpack_from(">II", data, 20 + slot * 64)
        if not size:
            continue
        fetch = struct.unpack_from(">3I", data, 20 + slot * 64 + 40)
        w, h, pitch = (fetch[2] & 0x1fff) + 1, (fetch[2] >> 13) + 1, (fetch[0] >> 22) * 32
        body = bytearray(data[2048 + offset:2048 + offset + size])
        body[0::2], body[1::2] = body[1::2], body[0::2]
        rows = (h + 3) // 4
        header = struct.pack("<4s7I44x2I4s5I5I", b"DDS ", 124, 0x1007, rows * 4, pitch, len(body), 0, 0,
                             32, 4, b"DXT5", 0, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0)
        yield slot, Image.open(io.BytesIO(header + body[:rows * pitch * 4])).convert("RGB").crop((0, 0, w, h))


def sending(work):
    from PIL import Image, ImageChops, ImageStat
    aurora = "Hdd1/Apps/Aurora/Data/GameData/"
    b = Bench(work, "sending", {f"{aurora}{T}_00000018/GC{T}.asset": b"old cover", f"{aurora}{T}_00000019/a.bin": b"x",
                                f"Hdd1/Apps/Omni360/CustomArt/{T}.logo.png": b"old logo"})
    code, out = b.run("art", "both")
    check(code == 0 and b.untouched(), "both: sent, other files unchanged", out)
    check(len(b.ftp.writes) == 10 and all(T in p or p.endswith("/CustomCovers") for p in b.ftp.writes),
          "only Driver 2's files, in both of its Aurora folders", b.ftp.writes)
    kept = {p.relative_to(b.work / "backup").as_posix().partition("/")[2]: p.read_bytes()
            for p in (b.work / "backup").rglob("*") if p.is_file()}
    check(kept == {f"{aurora}{T}_00000018/GC{T}.asset": b"old cover",
                   f"Hdd1/Apps/Omni360/CustomArt/{T}.logo.png": b"old logo"}, "what was there is kept on the PC", kept)

    files = {n: CACHE / artwork.SOURCES[n][0] for n in artwork.SOURCES}
    art = {n: Image.open(p).convert("RGBA" if n in ("logo", "title") else "RGB") for n, p in files.items()}
    art["front"] = art["front"].crop((0, artwork.FRONT_TOP, *art["front"].size))
    art["logo"], art["title"] = artwork.trimmed(art["logo"]), artwork.trimmed(art["title"])
    wanted = {0: artwork.small_icon(art), 1: artwork.banner(art), 2: artwork.full_cover(art),
              4: art["background"].resize((1280, 720), Image.LANCZOS)}
    seen = {}
    for kind in ("GL", "GC", "BK"):
        seen.update(textures((b.root / aurora / f"{T}_00000019" / f"{kind}{T}.asset").read_bytes()))
    off = {s: max(ImageStat.Stat(ImageChops.difference(seen[s], wanted[s])).mean) if s in seen and
           seen[s].size == wanted[s].size else 999 for s in wanted}
    # The small icon loses the most to DXT5, about 6; a wrong byte order or place gives far more.
    check(seen.keys() == wanted.keys() and max(off.values()) < 7, f"Aurora's pictures decode right, off by {off}")
    omni = b.root / "Hdd1/Apps/Omni360"
    sizes = [Image.open(omni / p).size for p in (f"CustomCovers/{T}.jpg", f"CustomArt/{T}.bg.jpg", f"CustomArt/{T}.logo.png")]
    check(sizes == [(418, 512), (1280, 720), (600, 210)], "Omni360's pictures have the right sizes", sizes)
    code, out = b.run("art", "both")
    check(code == 0 and not b.ftp.writes, "a second time: nothing to send", out)


def refusals(work):
    b = Bench(work, "refusals", {})
    game = b.root / f"Hdd1/Apps/Aurora/Data/GameData/{T}_00000018"

    def refused(what, words, *args, writes=0, **options):
        code, out = b.run(*args, **options)
        check(code != 0 and words in out and "Traceback" not in out and len(b.ftp.writes) == writes and b.untouched(), what, out)

    refused("Pillow missing", "sudo apt install python3-pil", "art", "both", before="sys.modules['PIL'] = None")
    refused("a wrong word", "art omni360|aurora|both", "art", "xbmc")
    refused("AURORA_DIR wrong", "check AURORA_DIR", "art", "aurora", AURORA_DIR="/Hdd1/Apps/Omni360")
    refused("no console", "refused", "art", "aurora", before="ftplib.FTP.port = 1")
    cover = b.site / artwork.SOURCES["back"][0]
    cover.write_bytes(b"something else")
    refused("a link that gives another picture", "does not give the expected picture", "art", "aurora")
    cover.unlink()
    refused("a dead link", "answers 404", "art", "aurora")
    refused("no Internet", "Cannot download", "art", "omni360", before="artwork.SITE = 'http://127.0.0.1:1/'; import shutil; "
            f"shutil.rmtree({str(b.work / 'download')!r}, True)")
    os.rename(game, b.root / "away")
    b.others = {p: d for p, d in b.others.items() if T not in p}
    refused("the game is not in Aurora yet", "has not detected the game yet", "art", "aurora")
    refused("the same with both: Omni360 is still done", "has not detected the game yet", "art", "both", writes=4)
    code, out = b.run("log")
    check(code != 0 and "set XBOX_DIR" in out, "the game's own commands still ask for XBOX_DIR", out)


def main():
    artwork.pillow()
    artwork.download(artwork.SOURCES, CACHE)
    with tempfile.TemporaryDirectory() as work, ThreadPoolExecutor() as pool:
        for job in [pool.submit(f, Path(work)) for f in (sending, refusals)]:
            job.result()
    print(f"{len(failed)} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
