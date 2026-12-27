#!/usr/bin/env python3
"""Usage: readme_art.py FONT.ttf. Draws the READMEs' two pictures of the controls, docs/images/controls-*.png:
page_art.py's controller on a plain background, with config.ini's layout, in the arrangement of the options'
controller pages. Needs Pillow and a condensed bold font (Roboto Condensed Bold). Nothing here is from the discs."""
import pathlib, sys
from PIL import Image, ImageDraw, ImageFont
import page_art

S = 2  # pixels of the picture for one of the game's page
BACK, WHITE, DARK = (30, 30, 34), (244, 244, 244), (8, 8, 8)
LEFT, TOP, RIGHT, BOTTOM = -12, 48, 652, 454  # the part of the 640x512 page kept

# Text: (x, y of its middle, anchor: left, middle or right). Lines: their points. All on the game's page.
COMMON = {
    "texts": [(283, 128, "m", "Change View"), (357, 128, "m", "Pause")],
    "lines": [[(283, 137), (283, 208)], [(357, 137), (357, 208)]],
}
PAGES = {
    "driving": {
        "title": "Controls - Driving",
        "texts": [(153, 120, "r", "Brake, Reverse"), (110, 152, "r", "Steer Harder"), (137, 222, "r", "Steer"),
                  (97, 297, "r", "Steer"), (532, 120, "l", "Accelerate"), (566, 152, "l", "Horn, Siren"),
                  (515, 190, "l", "Get Out of the Car"), (548, 218, "l", "Wheelspin"), (533, 244, "l", "Handbrake")],
        "lines": [[(159, 120), (223, 120), (223, 129)], [(116, 152), (207, 152), (207, 162)],
                  [(143, 222), (175, 222), (215, 218)], [(103, 297), (238, 297), (256, 279)],
                  [(526, 120), (418, 120), (418, 129)], [(560, 152), (436, 152), (436, 162)],
                  [(437, 190), (509, 190)], [(462, 218), (542, 218)], [(437, 244), (527, 244)]],
    },
    "on-foot": {
        "title": "Controls - On Foot",
        "texts": [(140, 120, "r", "Walk Back"), (146, 216, "r", "Move"), (97, 297, "r", "Move"),
                  (548, 120, "l", "Walk Forward"), (515, 190, "l", "Action, Get in a Car"),
                  (503, 244, "l", "Action, Get in a Car")],
        "lines": [[(146, 120), (223, 120), (223, 129)], [(152, 216), (182, 216), (215, 218)],
                  [(103, 297), (238, 297), (256, 279)], [(542, 120), (418, 120), (418, 129)],
                  [(437, 190), (509, 190)], [(437, 244), (497, 244)]],
    },
}


def large(w, h, cx, cy, draw):
    """One of page_art.py's drawings, S times the page's size."""
    c = page_art.Canvas(w, h, cx, cy)
    draw(c)
    return c.done()


def main():
    page_art.K = 8
    page_art.Canvas.done = lambda c: c.im.resize((c.im.width * S // page_art.K, c.im.height * S // page_art.K), Image.BOX)
    font, title = ImageFont.truetype(sys.argv[1], 15 * S), ImageFont.truetype(sys.argv[1], 25 * S)
    pad = page_art.controller()
    out_dir = pathlib.Path(__file__).resolve().parents[2] / "docs" / "images"
    out_dir.mkdir(exist_ok=True)

    def at(x, y):
        return (round((x - LEFT) * S), round((y - TOP) * S))

    for name, page in PAGES.items():
        im = Image.new("RGB", ((RIGHT - LEFT) * S, (BOTTOM - TOP) * S), BACK)
        im.paste(pad, at(page_art.X0, page_art.Y0), pad)
        d = ImageDraw.Draw(im)

        def text(x, y, anchor, s, f=font):
            d.text(at(x + 1, y + 1), s, font=f, fill=DARK, anchor=anchor + "m")
            d.text(at(x, y), s, font=f, fill=WHITE, anchor=anchor + "m")

        def stamp(x, y, w, draw):
            i = large(w, w, w / 2, w / 2, draw)
            im.paste(i, at(x - w / 2, y - w / 2), i)

        fine = Image.new("RGBA", (im.width * 4, im.height * 4))  # the lines, four times as large to smooth them
        f = ImageDraw.Draw(fine)
        for o, color in (1, DARK), (0, WHITE):
            for line in page["lines"] + COMMON["lines"]:
                f.line([(4 * a, 4 * b) for a, b in (at(x + o, y + o) for x, y in line)], fill=color, width=6 * S, joint="curve")
        fine = fine.resize(im.size, Image.LANCZOS)
        im.paste(fine, (0, 0), fine)
        for t in page["texts"] + COMMON["texts"]:
            text(*t)
        text(67, 72, "l", page["title"], title)

        # The looks' box.
        d.rounded_rectangle([at(404, 347), at(594, 449)], 5 * S, fill=(18, 18, 20), outline=(96, 96, 100), width=S)
        for y, s in (364, "Look Left"), (395, "Look Right"), (428, "Look Behind"):
            text(515 if y < 428 else 509, y, "r", s)
        for y, dx in (364, -1), (395, 1):
            stamp(560, y, 29, lambda c: page_art.stick(c, "R"))
            stamp(560 + 17 * dx, y, 16, lambda c: c.arrow(0, 0, dx, 0, 5, WHITE))
        stamp(536, 428, 29, lambda c: c.button("X", 0, 0, 9.5))
        stamp(569, 424, 29, lambda c: page_art.stick(c, "R"))
        stamp(569, 441, 16, lambda c: c.arrow(0, 0, 0, 1, 5, WHITE))

        im.save(out_dir / f"controls-{name}.png", optimize=True)
        print(out_dir / f"controls-{name}.png", im.size)


if __name__ == "__main__":
    main()
