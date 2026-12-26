"""deploy.py art: Driver 2's pictures for the console's dashboards, Omni360 and Aurora.

They are downloaded from the LaunchBox Games Database and belong to their owners: the repository
holds only the links, never the pictures. Only files named after the game's title ID are written.
"""
import hashlib
import io
import math
import os
import posixpath
import re
import struct
import time
import urllib.error
import urllib.request
from concurrent.futures import ProcessPoolExecutor
from ftplib import error_perm
from pathlib import Path

TITLE = "52443201"  # TITLE_ID in CMakeLists.txt
PAGE = "https://gamesdb.launchbox-app.com/games/images/499-driver-2-the-wheelman-is-back"
SITE = "https://images.launchbox-app.com/"
SOURCES = {  # name: file on SITE, sha256
    "front": ("b7122cae-0ffc-411d-bda3-f8050dc76048.png",
              "b54b8300d722962c5b537a007e018eb83ec631c6f996dfea6c5ad35ee5e4e460"),
    "background": ("r2_e66a6ae0-6319-480a-aeb1-69aa7dd11bc2.png",
                   "4c68e5dde4910b459879e62383bb7afd7ab22ddd3032973a8204d789a7fafb5b"),
    "logo": ("r2_d7bd1390-b883-416a-bcb1-3452dba9b435.png",
             "9e634d80f33545ea12738c84770117eb976a07400fec78c0e168584509aebbb6"),
    "title": ("48fa84bd-5163-40ab-9321-427d3525bb1b.png",
              "149999b3d9230d079fa1eb69f280419914ba2d0e66fa7f867d8e1a55a92a9ab7"),
    "back": ("4718eeef-5c0f-4d03-b374-a154958ae8c9.jpg",
             "49c766c482d2bdcdf639ec26103fa69dc0d344d730b5581fb998683df2282539"),
    "day": ("426611ec-0e12-43df-9a13-ac6f44826f7c.png", "f754643a439c8f7fdf8f6dcff2073bac39f1a214f40bd7dde6ffd153d2cb691e"),
    "night": ("01485548-c425-4b74-8b12-2dcfb99e0ee2.png", "2f29bc19be3bcf5a2995d230d55e25352aef2fac80cc664a0af32a673aed112c"),
}
NEEDS = {"omni360": ("front", "background", "logo"), "aurora": tuple(SOURCES)}
FRONT_TOP = 57  # below the PlayStation band of the front cover


class Failure(Exception):
    pass


# Download

def download(names, folder):
    """The pictures' files; those already in the folder are not downloaded again."""
    folder.mkdir(parents=True, exist_ok=True)
    files = {}
    for name in names:
        remote, digest = SOURCES[name]
        files[name] = path = folder / remote
        if path.exists() and hashlib.sha256(path.read_bytes()).hexdigest() == digest:
            continue
        print(f"downloading {SITE}{remote}", flush=True)
        try:
            request = urllib.request.Request(SITE + remote, headers={"User-Agent": "deploy.py"})
            with urllib.request.urlopen(request, timeout=60) as answer:
                data = answer.read()
        except urllib.error.HTTPError as e:
            raise Failure(f"This link does not work any more (the site answers {e.code}): {SITE}{remote}\n"
                          f"It is the \"{name}\" picture of SOURCES in artwork.py. The game's pictures: {PAGE}")
        except OSError as e:
            raise Failure(f"Cannot download {SITE}{remote}: {getattr(e, 'reason', e)}\n"
                          "Check the PC's Internet connection, then try again.")
        if hashlib.sha256(data).hexdigest() != digest:
            raise Failure(f"This link does not give the expected picture any more: {SITE}{remote}\n"
                          f"It is the \"{name}\" picture of SOURCES in artwork.py. The game's pictures: {PAGE}")
        path.write_bytes(data)
    return files


# Pictures. Pillow is only imported here: the rest of deploy.py works without it.

def pillow():
    try:
        import PIL.Image
    except ImportError:
        raise Failure("The pictures need Pillow, which this Python lacks. Install it, then try again:\n"
                      "  sudo apt install python3-pil       (Debian, Ubuntu)\n"
                      "  python3 -m pip install Pillow      (elsewhere)")
    return PIL.Image


def smooth():
    return pillow().LANCZOS


def fit(image, w, h, x=.5, y=.5):
    """Fills w x h; x and y: which part is kept."""
    k = max(w / image.width, h / image.height)
    image = image.resize((max(w, round(image.width * k)), max(h, round(image.height * k))), smooth())
    left, top = round((image.width - w) * x), round((image.height - h) * y)
    return image.crop((left, top, left + w, top + h))


def widen(image, w):
    return image.resize((w, round(image.height * w / image.width)), smooth())


def trimmed(image):
    return image.crop(image.getchannel("A").getbbox())


def saved(image, kind, **options):
    out = io.BytesIO()
    image.save(out, kind, **options)
    return out.getvalue()


def omni360_files(files):
    Image = pillow()
    front = Image.open(files["front"]).convert("RGB")
    front = front.crop((0, FRONT_TOP, front.width, front.height))  # Omni360 draws its own band
    background = Image.open(files["background"]).convert("RGB")
    return {
        f"CustomCovers/{TITLE}.jpg": saved(fit(front, 418, 512), "JPEG", quality=95, subsampling=0),
        f"CustomArt/{TITLE}.bg.jpg": saved(background.resize((1280, 720), smooth()), "JPEG", quality=92, subsampling=0),
        f"CustomArt/{TITLE}.logo.png": saved(Image.open(files["logo"]).convert("RGBA"), "PNG"),
    }


def band(w, h, stripes):
    """The band at the top of a cover, drawn here, with nobody's logo."""
    from PIL import ImageDraw, ImageFont
    image = pillow().new("RGB", (w * 4, h * 4), (250, 250, 250))
    draw = ImageDraw.Draw(image)
    if stripes:
        for left, color in ((.66, (214, 232, 170)), (.70, (150, 198, 60)), (.78, (112, 172, 36)), (.90, (78, 138, 26))):
            x = image.width * left
            draw.ellipse((x, -image.height * 4, x + image.height * 12, image.height * 5.5), fill=color)
    try:
        font = ImageFont.load_default(h * (2 if stripes else 1.9))
    except (TypeError, ImportError, OSError):  # an old Pillow, or one without FreeType: no text
        font = None
    if font:
        draw.text((h * .9, image.height / 2), "XBOX", (120, 176, 40), font, "lm")
        draw.text((h * .9 + draw.textlength("XBOX ", font), image.height / 2), "360", (130, 130, 130), font, "lm")
    return image.resize((w, h), smooth())


def full_cover(art):
    """900x600: back, spine, front."""
    from PIL import ImageEnhance
    Image = pillow()
    cover = Image.new("RGB", (900, 600), (12, 8, 8))
    cover.paste(ImageEnhance.Brightness(fit(art["background"], 429, 600)).enhance(.35), (0, 0))
    back = widen(art["back"], 429)
    cover.paste(back, (0, 0))
    for x, name in ((8, "day"), (218, "night")):
        cover.paste(fit(art[name], 203, 152), (x, back.height + (600 - back.height - 152) // 2))
    cover.paste(band(159, 43, False).rotate(-90, expand=True), (429, 0))
    title = widen(art["title"], 400).rotate(-math.degrees(math.atan(.17)), expand=True, resample=Image.BICUBIC)
    title = widen(trimmed(title), 190)
    title = title.resize((title.width, min(title.height, 36)), smooth()).rotate(-90, expand=True)
    cover.paste(title, (429 + (43 - title.width) // 2, 300), title)
    cover.paste(band(428, 69, True), (472, 0))
    cover.paste(fit(art["front"], 428, 531, .5, 0), (472, 69))
    return cover


def small_icon(art):
    icon = fit(art["background"].crop((560, 0, 1360, 800)), 64, 64)
    title = widen(art["title"], 60)
    icon.paste(title, (2, 28), title)
    return icon


def banner(art):
    image = fit(art["background"].crop((0, 200, 500, 313)), 420, 95)
    mask = pillow().new("L", (147, 95), 255)
    for x in range(16):  # both sides fade
        mask.paste(x * 16, (x, 0, x + 1, 95))
        mask.paste(x * 16, (146 - x, 0, 147 - x, 95))
    image.paste(fit(art["background"].crop((420, 0, 1420, 646)), 147, 95), (20, 0), mask)
    logo = widen(art["logo"], 190)
    image.paste(logo, (205, (95 - logo.height) // 2), logo)
    return image


def aurora_files(files):
    Image = pillow()
    art = {name: Image.open(path).convert("RGBA" if name in ("logo", "title") else "RGB") for name, path in files.items()}
    art["front"] = art["front"].crop((0, FRONT_TOP, art["front"].width, art["front"].height))
    art["logo"], art["title"] = trimmed(art["logo"]), trimmed(art["title"])
    background = art["background"].resize((1280, 720), smooth())
    with ProcessPoolExecutor() as pool:
        return {f"GC{TITLE}.asset": asset({2: full_cover(art)}, pool),
                f"GL{TITLE}.asset": asset({0: small_icon(art), 1: banner(art)}, pool),
                f"BK{TITLE}.asset": asset({4: background}, pool)}


# Aurora's .asset: a 2048-byte header, big endian, then the textures, 4 KB aligned.
#   "RXEA", version 1, size of the textures, bit mask of the slots in use, number of screenshots
#   25 slots of 64 bytes: offset, size, 0, then a D3DTexture (Xenos fetch constant)
# Slots: 0 icon, 1 banner, 2 cover, 4 background, 5 and after screenshots.

def asset(images, pool):
    header, body = bytearray(2048), b""
    for slot, image in images.items():
        w, h = image.size
        pitch = (w + 127) // 128 * 128
        data = texture(image, pitch, pool)
        struct.pack_into(">16I", header, 20 + slot * 64, len(body), len(data), 0,
                         3, 1, 0, 0, 0, 0xffff0000, 0xffff0000,
                         pitch // 32 << 22 | 2, 1 << 6 | 20, (h - 1) << 13 | (w - 1),  # linear DXT5, 16-bit swapped
                         0xd10, 0, 0xa00)
        body += data
    struct.pack_into(">4s4I", header, 0, b"RXEA", 1, len(body), sum(1 << slot for slot in images), 0)
    return bytes(header) + body


def texture(image, pitch, pool):
    w, h = (image.width + 3) // 4 * 4, (image.height + 3) // 4 * 4
    padded = image.crop((0, 0, w, h))
    for y in range(image.height, h):
        padded.paste(image.crop((0, image.height - 1, image.width, image.height)), (0, y))
    data = padded.tobytes()
    rows = [data[y * w * 3:(y + 4) * w * 3] for y in range(0, h, 4)]
    out = bytearray(b"".join(row.ljust(pitch * 4, b"\0") for row in pool.map(dxt5_row, rows, chunksize=4)))
    out += bytes(-len(out) % (pitch * 4 * 32))
    out[0::2], out[1::2] = out[1::2], out[0::2]
    return bytes(out)


def dxt5_row(row):
    """Four lines of RGB pixels."""
    stride, out, known = len(row) // 4, [], {}
    for x in range(0, stride, 12):
        key = b"".join(row[y * stride + x:y * stride + x + 12] for y in range(4))
        if key not in known:
            known[key] = dxt5_block([tuple(key[i:i + 3]) for i in range(0, 48, 3)])
        out.append(known[key])
    return b"".join(out)


def to565(color):
    return tuple(max(0, min(top, round(c * top / 255))) for c, top in zip(color, (31, 63, 31)))


def nearest(pixels, a, b):
    a, b = ([c * 255 / top for c, top in zip(color, (31, 63, 31))] for color in (a, b))
    palette = a, b, [(2 * x + y) / 3 for x, y in zip(a, b)], [(x + 2 * y) / 3 for x, y in zip(a, b)]
    error, indices = 0, []
    for r, g, l in pixels:
        distances = [(r - c[0]) ** 2 + (g - c[1]) ** 2 + (l - c[2]) ** 2 for c in palette]
        best = min(distances)
        error += best
        indices.append(distances.index(best))
    return error, indices


def dxt5_block(pixels):
    """16 opaque pixels: the ends of their main axis, then refined by least squares."""
    mean = [sum(p[i] for p in pixels) / 16 for i in range(3)]
    offsets = [[c - m for c, m in zip(p, mean)] for p in pixels]
    spread = [[sum(d[i] * d[j] for d in offsets) for j in range(3)] for i in range(3)]
    axis = max(offsets, key=lambda d: sum(c * c for c in d))
    if sum(c * c for c in axis) < 1:
        axis = [1, 1, 1]
    for _ in range(6):
        turned = [sum(m * c for m, c in zip(line, axis)) for line in spread]
        length = math.hypot(*turned)
        if length < 1e-6:
            break
        axis = [c / length for c in turned]
    length = math.hypot(*axis)
    axis = [c / length for c in axis]
    along = [sum(c * v for c, v in zip(d, axis)) for d in offsets]
    a, b = (to565([m + t * v for m, v in zip(mean, axis)]) for t in (max(along), min(along)))
    weights, best = (1, 0, 2 / 3, 1 / 3), None
    for _ in range(4):
        error, indices = nearest(pixels, a, b)
        if best and error >= best[0]:
            break
        best = error, a, b, indices
        part = [weights[i] for i in indices]
        aa, bb, ab = sum(t * t for t in part), sum((1 - t) ** 2 for t in part), sum(t * (1 - t) for t in part)
        det = aa * bb - ab * ab
        if abs(det) < 1e-6:
            break
        ax = [sum(t * p[k] for t, p in zip(part, pixels)) for k in range(3)]
        bx = [sum((1 - t) * p[k] for t, p in zip(part, pixels)) for k in range(3)]
        a, b = (to565([(p * m - q * ab) / det for p, q in zip(u, v)]) for u, v, m in ((ax, bx, bb), (bx, ax, aa)))
    _, a, b, indices = best
    a, b = (c[0] << 11 | c[1] << 5 | c[2] for c in (a, b))
    if a < b:
        a, b, indices = b, a, [(1, 0, 3, 2)[i] for i in indices]
    if a == b:
        indices = [0] * 16
    return struct.pack("<BB6xHHI", 255, 255, a, b, sum(i << 2 * n for n, i in enumerate(indices)))


# Console

def listing(ftp, folder):
    """{name: is it a folder}, or None when there is no such folder."""
    try:
        ftp.cwd(folder)
    except error_perm:
        return None
    lines = []
    ftp.retrlines("LIST", lines.append)
    fields = [(line, line.split(None, 8)) for line in lines]
    return {f[8]: line.startswith("d") for line, f in fields if len(f) == 9 and f[8] not in (".", "..")}


def is_omni360(ftp, folder):
    names = {n.lower() for n in listing(ftp, folder) or {}}
    return "omni360.xex" in names or "default.xex" in names and "library.cache" in names


def is_aurora(ftp, folder):
    names = {n.lower() for n in listing(ftp, folder) or {}}
    return "data" in names and ("aurora.xex" in names or "aurora" in posixpath.basename(folder).lower()) \
        and listing(ftp, folder + "/Data/GameData") is not None


def find(ftp, name, variable, is_it):
    """The folder of a dashboard on the console."""
    given = os.environ.get(variable, "").rstrip("/")
    if given:
        if not is_it(ftp, given):
            raise Failure(f"{given} is not {name}'s folder: check {variable}.")
        return given
    if is_it(ftp, "/Game"):  # the folder of whatever runs, often listed again under its drive
        return "/Game"
    found = []
    for drive in listing(ftp, "/") or {}:
        if not re.match(r"hdd1|usb|memunit", drive, re.I):
            continue
        tops = [f"/{drive}/{n}" for n, folder in (listing(ftp, "/" + drive) or {}).items() if folder]
        inside = [f"{top}/{n}" for top in tops if posixpath.basename(top).lower() not in ("content", "cache")
                  for n, folder in (listing(ftp, top) or {}).items() if folder]
        found += [f for f in tops + inside if name.lower() in posixpath.basename(f).lower() and is_it(ftp, f)]
    if not found:
        raise Failure(f"{name} was not found on the console. If it is there, give its folder in {variable}.")
    if len(found) > 1:
        raise Failure(f"{name} is there more than once: {', '.join(found)}. Give the right one in {variable}.")
    return found[0]


def find_omni360(ftp):
    return [find(ftp, "Omni360", "OMNI360_DIR", is_omni360)]


def find_aurora(ftp):
    """The game's own folders: their number depends on the console."""
    data = find(ftp, "Aurora", "AURORA_DIR", is_aurora) + "/Data/GameData"
    games = [f"{data}/{n}" for n, folder in listing(ftp, data).items()
             if folder and re.fullmatch(TITLE + "_[0-9a-f]{8}", n, re.I)]
    if not games:
        raise Failure("Aurora has not detected the game yet. On the console: start Aurora, check that the folder that\n"
                      "holds Driver 2 is in its settings (Content, Manage Paths), let it scan until the game shows up,\n"
                      "then try again.")
    return games


def fetch(ftp, path):
    folder, name = posixpath.split(path)
    here = listing(ftp, folder)
    if not here or name not in here:
        return None
    data = io.BytesIO()
    ftp.retrbinary("RETR " + name, data.write)
    return data.getvalue()


def send(ftp, files, backup):
    """Keeps every file that is about to be replaced, then sends and reads back."""
    old = {path: fetch(ftp, path) for path in files}
    changed = [path for path in files if old[path] != files[path]]
    kept = [path for path in changed if old[path] is not None]
    for path in kept:
        copy = backup / path.lstrip("/")
        copy.parent.mkdir(parents=True, exist_ok=True)
        copy.write_bytes(old[path])
    if kept:
        print(f"{len(kept)} pictures already there: copied to {backup}", flush=True)
    for path in changed:
        folder, name = posixpath.split(path)
        if listing(ftp, folder) is None:
            ftp.mkd(folder)
            ftp.cwd(folder)
        ftp.storbinary("STOR " + name, io.BytesIO(files[path]))
        if fetch(ftp, path) != files[path]:
            raise Failure(f"{path} is not right on the console: try again.")
        print(f"sent {path}", flush=True)
    if len(changed) < len(files):
        print(f"{len(files) - len(changed)} pictures were already right")


DASHBOARDS = {"omni360": (find_omni360, omni360_files), "aurora": (find_aurora, aurora_files)}


def main(which, connect, work):
    """connect: gives an FTP connection. work: the PC folder for downloads and copies."""
    pillow()
    folders, problems = {}, []
    ftp = connect()
    for name in DASHBOARDS if which == "both" else [which]:
        try:
            folders[name] = DASHBOARDS[name][0](ftp)
        except Failure as e:
            problems.append(f"{name}: nothing was sent. {e}")
    ftp.close()
    if folders:
        names = [n for n in SOURCES if any(n in NEEDS[d] for d in folders)]
        sources = download(names, work / "download")
        print("making the pictures", flush=True)
        files = {}
        for name in folders:
            made = DASHBOARDS[name][1]({n: sources[n] for n in NEEDS[name]})
            files.update({f"{folder}/{path}": data for folder in folders[name] for path, data in made.items()})
        ftp = connect()  # again: making them can outlast the console's patience
        send(ftp, files, work / "backup" / time.strftime("%Y%m%d-%H%M%S"))
        ftp.close()
        print("Restart the dashboard to see them.")
    if problems:
        raise Failure("\n".join(problems))
    return 0
