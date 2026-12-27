#!/usr/bin/env python3
"""Usage: page_art.py. Draws the Xbox 360 controller and the buttons of the options' controller pages, and
the buttons of the full-screen map; writes page_art.h and map_art.h, which page.cpp and map_buttons.cpp
unpack. Needs Pillow. Nothing here is from the discs."""
import pathlib
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageStat

K = 4  # drawn four times as large, then reduced
# The part of the 640x512 page drawn over; page.cpp has the same numbers.
X0, Y0, W, H = 88, 108, 476, 284
CELL, CELLS = 29, 21  # buttons, in a column: see the enum in page.cpp
COLORS = {"A": (98, 190, 50), "B": (214, 52, 40), "X": (48, 112, 214), "Y": (238, 186, 36)}
LETTERS = {  # strokes, from -1 to 1
    "A": [[(-.8, 1), (0, -1), (.8, 1)], [(-.5, .35), (.5, .35)]],
    "B": [[(-.65, 1), (-.65, -1), (.25, -1), (.62, -.75), (.62, -.3), (.25, -.05), (-.65, -.05)],
          [(.25, -.05), (.75, .2), (.75, .75), (.3, 1), (-.65, 1)]],
    "X": [[(-.8, -1), (.8, 1)], [(.8, -1), (-.8, 1)]],
    "Y": [[(-.85, -1), (0, .05), (.85, -1)], [(0, .05), (0, 1)]],
    "L": [[(-.6, -1), (-.6, 1), (.6, 1)]],
    "R": [[(-.6, 1), (-.6, -1), (.2, -1), (.6, -.7), (.6, -.3), (.2, 0), (-.6, 0)], [(0, 0), (.65, 1)]],
    "T": [[(-.75, -1), (.75, -1)], [(0, -1), (0, 1)]],
}


def bezier(a, b, c, d, n=24):
    return [tuple((1 - t) ** 3 * i + 3 * (1 - t) ** 2 * t * j + 3 * (1 - t) * t * t * k + t ** 3 * l
                  for i, j, k, l in zip(a, b, c, d)) for t in (i / n for i in range(1, n + 1))]


def path(start, *parts):
    points = [start]
    for part in parts:
        points += [part[0]] if len(part) == 1 else bezier(points[-1], *part)
    return points


def mirrored(points):
    return [(-x, y) for x, y in points]


class Canvas:
    """Coordinates around (cx, cy), in pixels of the page."""

    def __init__(self, w, h, cx, cy):
        self.cx, self.cy = cx, cy
        self.im = Image.new("RGBA", (w * K, h * K), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def at(self, points):
        return [((self.cx + x) * K, (self.cy + y) * K) for x, y in points]

    def mask(self, *polygons):
        mask = Image.new("L", self.im.size, 0)
        for p in polygons:
            ImageDraw.Draw(mask).polygon(self.at(p), fill=255)
        return mask

    def disc(self, x, y, r, color):
        self.d.ellipse(sum(self.at([(x - r, y - r), (x + r, y + r)]), ()), fill=color)

    def box(self, x0, y0, x1, y1, r, color):
        self.d.rounded_rectangle(sum(self.at([(x0, y0), (x1, y1)]), ()), r * K, fill=color)

    def ball(self, x, y, r, edge, light, dx=-.25, dy=-.3, n=20):
        for i in range(n):
            t = i / n
            self.disc(x + dx * r * t, y + dy * r * t, r * (1 - t), tuple(int(a + (b - a) * t) for a, b in zip(edge, light)))

    def letter(self, c, x, y, w, h, thick, color=(250, 250, 250)):
        for line in LETTERS[c]:
            self.d.line(self.at([(x + a * w, y + b * h) for a, b in line]), fill=color, width=int(thick * K), joint="curve")

    def button(self, c, x, y, r):
        self.disc(x, y, r + 1.5, (30, 30, 26))
        self.disc(x, y, r, tuple(v * 3 // 4 for v in COLORS[c]))
        self.disc(x, y, r - 1, COLORS[c])  # flat: the page has one shade of each, others would be dithered
        self.letter(c, x + .6, y + .8, r * .52, r * .52, r * .24, (20, 20, 16))
        self.letter(c, x, y, r * .52, r * .52, r * .24)

    def solid(self, mask, low, high, soft):
        """Lit from the top left: a blurred mask, less itself a little further."""
        blurred, o = mask.filter(ImageFilter.GaussianBlur(soft * K)), int(soft * .7 * K)
        a, b = ImageChops.offset(blurred, -o, -o), ImageChops.offset(blurred, o, o)
        middle = (low + high) // 2
        g = Image.new("L", mask.size, middle)
        g = ImageChops.add(g, ImageChops.subtract(a, b).point(lambda v: int(v * (high - middle) / 255 * 1.3)))
        g = ImageChops.subtract(g, ImageChops.subtract(b, a).point(lambda v: int(v * (middle - low) / 255 * 1.6)))
        self.im.paste(Image.merge("RGB", (g, g, g.point(lambda v: int(v * .97)))), (0, 0), mask)
        self.im.paste((40, 40, 34), (0, 0), ImageChops.subtract(mask, mask.filter(ImageFilter.MinFilter(5))).point(lambda v: v * 2 // 3))

    def arrow(self, x, y, dx, dy, a, color):
        self.d.polygon(self.at([(x + dx * a, y + dy * a), (x + dy * a - dx * a * .5, y + dx * a - dy * a * .5),
                                (x - dy * a - dx * a * .5, y - dx * a - dy * a * .5)]), fill=color)

    def cross(self, x, y, r, w, color):
        self.box(x - w, y - r, x + w, y + r, w * .4, color)
        self.box(x - r, y - w, x + r, y + w, w * .4, color)

    def done(self):
        return self.im.resize((self.im.width // K, self.im.height // K), Image.BOX)


def controller():
    c = Canvas(W, H, 320 - X0, 142 - Y0)
    half = path((0, 38), [(-28, 38), (-40, 33), (-52, 30)], [(-80, 22), (-122, 18), (-142, 34)],
                [(-166, 54), (-182, 112), (-190, 168)], [(-198, 222), (-184, 250), (-160, 246)],
                [(-134, 242), (-122, 206), (-98, 188)], [(-80, 176), (-50, 176), (0, 176)])
    bumper = path((-54, 20), [(-80, 8), (-124, 8), (-150, 34)], [(-154, 42)], [(-120, 40)], [(-52, 34)])
    trigger = path((-128, 20), [(-122, -14), (-112, -26), (-100, -26)], [(-86, -26), (-82, -12), (-80, 16)])
    c.solid(c.mask(trigger, mirrored(trigger)), 60, 170, 7)
    c.solid(c.mask(bumper, mirrored(bumper)), 70, 215, 5)
    c.solid(c.mask(half + mirrored(half)[::-1]), 70, 250, 17)
    for x, y in (-103, 76), (55, 128):  # sticks
        c.ball(x, y, 33, (120, 120, 116), (150, 150, 146), 0, 0)
        c.disc(x, y, 29, (26, 26, 22))
        c.ball(x, y, 24, (52, 52, 48), (104, 104, 98))
        c.ball(x, y, 15, (84, 84, 78), (56, 56, 52), .1, .2)
    c.ball(-55, 128, 32, (116, 116, 112), (158, 158, 154), 0, 0)
    c.disc(-55, 128, 28, (140, 140, 136))
    c.cross(-54, 130, 23, 8, (40, 40, 36))
    c.cross(-55, 128, 23, 8, (92, 92, 86))
    c.ball(-55, 128, 7, (70, 70, 64), (92, 92, 86), 0, 0)
    for dx, dy in (0, -1), (0, 1), (-1, 0), (1, 0):
        c.arrow(-55 + 18 * dx, 128 + 18 * dy, dx, dy, 3.4, (200, 200, 196))
    c.disc(0, 76, 20, (110, 110, 106))  # guide button, without its logo
    c.ball(0, 76, 18, (190, 190, 186), (246, 246, 246))
    c.d.arc(sum(c.at([(-18, 58), (18, 94)]), ()), 180, 270, fill=COLORS["A"], width=int(3.4 * K))
    for side in -1, 1:  # back, start
        c.box(37 * side - 10, 70, 37 * side + 10, 82, 6, (60, 60, 54))
        c.box(37 * side - 9, 70.5, 37 * side + 9, 80.5, 5, (150, 150, 146))
        c.arrow(37 * side, 75.5, side, 0, 4, (40, 40, 36))
    for name, x, y in ("Y", 103, 52), ("X", 79, 76), ("B", 127, 76), ("A", 103, 100):
        c.disc(x, y, 14.5, (136, 136, 132))
        c.button(name, x, y, 12)
    return c.done()


def plate(c, name):
    """LB, RB, LT, RT."""
    c.box(-13, -9, 13, 9, 4, (30, 30, 26))
    c.box(-12, -8, 12, 8, 3.5, (172, 172, 168))
    c.box(-11, -7, 11, 7, 3, (72, 72, 68))
    for letter, x in zip(name, (-4.6, 4.8)):
        c.letter(letter, x, 0, 3.8, 4.4, 2)


def stick(c, name, x=0, y=0):
    for r, g in (11, 170), (9.6, 30), (7.6, 84):
        c.disc(x, y, r, (g, g, g - 4))
    c.letter(name, x, y, 3.6, 3.8, 1.5)


def dpad(c, x=0, y=0):
    c.cross(x, y, 11, 4.6, (30, 30, 26))
    c.cross(x, y, 10, 3.6, (172, 172, 168))


def back_start(c, side):
    c.box(-12, -7.5, 12, 7.5, 7.5, (30, 30, 26))
    c.box(-11, -6.5, 11, 6.5, 6.5, (150, 150, 146))
    c.arrow(0, 0, side, 0, 5, (30, 30, 26))


def buttons():
    """In page.cpp's order."""
    cells = []

    def cell():
        cells.append(Canvas(CELL, CELL, CELL / 2, CELL / 2))
        return cells[-1]
    for r in 12, 9.5:
        for name in "ABXY":
            cell().button(name, 0, 0, r)
    for name in "LB", "RB", "LT", "RT":
        plate(cell(), name)
    for name in "LR":
        stick(cell(), name)
    dpad(cell())
    for side in -1, 1:
        back_start(cell(), side)
    for dx, dy in (-1, 0), (1, 0), (0, -1), (0, 1):
        c = cell()
        c.arrow(0, 0, dx, dy, 6.4, (20, 20, 16))
        c.arrow(0, 0, dx, dy, 5, (246, 246, 246))
    assert len(cells) == CELLS
    column = Image.new("RGBA", (CELL, CELL * CELLS))
    for i, c in enumerate(cells):
        column.paste(c.done(), (0, i * CELL))
    return column


def shadow():
    """Hides the PlayStation's pad: around it, and over what's left of it."""
    m = Image.new("L", (640, 512), 0)
    ImageDraw.Draw(m).polygon([(150, 130), (235, 130), (245, 170), (400, 170), (410, 130), (485, 130), (530, 190), (548, 412), (455, 412),
                               (410, 345), (340, 335), (300, 345), (230, 355), (190, 412), (100, 412), (108, 270), (125, 190)], fill=255)
    m = m.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(7))
    return bytes(min(15, v * 19 // 255) for v in m.crop((X0, Y0, X0 + W, Y0 + H)).tobytes())


def pack(data):
    """c < 128: c + 1 bytes as they are. Otherwise c - 124 bytes from up to 65535 bytes before (16 bits, low byte first)."""
    out, plain, seen, i = bytearray(), bytearray(), {}, 0

    def flush():
        while plain:
            out.append(min(128, len(plain)) - 1)
            out.extend(plain[:128])
            del plain[:128]
    while i < len(data):
        best, where = 0, 0
        for j in reversed(seen.get(data[i:i + 4], [])[-64:]):
            if i - j > 65535:
                break
            n = 4
            while n < 131 and i + n < len(data) and data[j + n] == data[i + n]:
                n += 1
            if n > best:
                best, where = n, i - j
        step = best or 1
        if best:
            flush()
            out += bytes((best + 124, where & 255, where >> 8))
        else:
            plain.append(data[i])
        for k in range(i, i + step):
            seen.setdefault(data[k:k + 4], []).append(k)
        i += step
    flush()
    return bytes(out)


def map_buttons():
    """For the full-screen map, in map_buttons.cpp's order: 64x64, 4 bits, each after its own 16 colours, as the
    PlayStation's video memory has them. 0 is transparent, 1 the edge, half transparent."""
    global K
    K, before = 32, K
    data = b""

    def add(size, draw):
        nonlocal data
        c = Canvas(size, size, size / 2, size / 2)
        draw(c)
        im = c.im.resize((64, 64), Image.BOX)
        rgb, alpha = im.convert("RGB"), im.getchannel("A")
        solid, edge = alpha.point(lambda v: 255 * (v >= 176)), alpha.point(lambda v: 255 * (64 <= v < 176))
        # Colours are chosen among the solid pixels only.
        pixels = [p for p, a in zip(rgb.getdata(), solid.getdata()) if a]
        row = Image.new("RGB", (len(pixels), 1))
        row.putdata(pixels)
        table = row.quantize(14, method=Image.MEDIANCUT, kmeans=3, dither=Image.NONE)
        indices = rgb.quantize(palette=table, dither=Image.NONE).tobytes()
        colors = [tuple((table.getpalette() + [0] * 42)[i * 3:i * 3 + 3]) for i in range(14)]
        colors.insert(0, tuple(int(v) for v in ImageStat.Stat(rgb, edge).mean))
        words = [0] + [sum(min(31, (v + 4) // 8) << 5 * i for i, v in enumerate(c)) for c in colors]
        words[1] |= 0x8000
        assert all(words[1:3])
        data += b"".join(w.to_bytes(2, "little") for w in words)
        p = [2 + i if s else 1 if e else 0 for i, s, e in zip(indices, solid.tobytes(), edge.tobytes())]
        data += bytes(a | b << 4 for a, b in zip(p[::2], p[1::2]))

    for name in "ABXY":
        add(28, lambda c: c.button(name, 0, 0, 12))
    for name in "LB", "RB", "LT", "RT":
        add(28, lambda c: plate(c, name))
    for name in "LR":
        add(28, lambda c: stick(c, name))
    add(23, dpad)
    for side in -1, 1:
        add(28, lambda c: back_start(c, side))
    for draw in (lambda *at: stick(at[0], "L", *at[1:])), (lambda *at: stick(at[0], "R", *at[1:])), dpad:
        for dx, dy in (-1, 0), (1, 0), (0, -1), (0, 1):  # pushed that way
            def pushed(c):
                draw(c, -4.5 * dx, -4.5 * dy)
                c.arrow(9.8 * dx, 9.8 * dy, dx, dy, 5.9, (20, 20, 16))
                c.arrow(9.8 * dx, 9.8 * dy, dx, dy, 4.3, (246, 246, 246))
            add(32, pushed)
    K = before
    return data


def write(name, size, data, *more):
    packed = pack(data)
    lines = [",".join(map(str, packed[i:i + 40])) + "," for i in range(0, len(packed), 40)]
    (pathlib.Path(__file__).parent / name).write_text(
        "/* Made by page_art.py: don't edit. */\n"
        f"enum {{ {size} = {len(data)} }};\n" + "".join(more) +
        f"static const unsigned char s_art[{len(packed)}] = {{\n" + "\n".join(lines) + "\n};\n")
    print(f"{name}: {len(data)} bytes, {len(packed)} packed")


def main():
    pad, column = controller(), buttons()
    both = Image.new("RGB", (W + CELL, max(H, CELL * CELLS)))
    both.paste(pad.convert("RGB"), (0, 0))
    both.paste(column.convert("RGB"), (W, 0))
    palette = [v for i in range(40) for v in (i * 255 // 39, i * 255 // 39, i * 247 // 39)]
    palette += [v * i // 6 for c in COLORS.values() for i in range(1, 7) for v in c]
    table = Image.new("P", (1, 1))
    table.putpalette(palette)
    both = both.quantize(palette=table, dither=Image.NONE)
    data = b""
    for im, x in (pad, 0), (column, W):
        alpha = bytes((v * 7 + 127) // 255 for v in im.getchannel("A").tobytes())
        color = both.crop((x, 0, x + im.width, im.height)).tobytes()
        data += bytes(c if a else 0 for c, a in zip(color, alpha)) + alpha
    data += shadow()
    write("page_art.h", "ART_SIZE", data, f"static const unsigned char s_artPalette[192] = {{ {','.join(map(str, palette))} }};\n")
    write("map_art.h", "MAP_ART_SIZE", map_buttons())


if __name__ == "__main__":
    main()
