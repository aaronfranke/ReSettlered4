#!/usr/bin/env python3
"""Draw the ReSettlered IV logo: a gold blackletter R with a Roman IV.

    tools/logo.py [--font FONT.ttf] [--out assets]

ReSettlered II's logo with IV in place of II (owner, 2026-12-06): the R in
UnifrakturCook (third_party/unifrakturcook, SIL Open Font License), gold
from light at the top to deep orange at the bottom, with a dark brown
outline and a drop shadow; it fills the picture. A large IV in Roman
capitals (Cinzel Black, third_party/cinzel, SIL Open Font License) lies
over its lower right leg, in the same gold, with a thinner and darker
outline and a shadow of its own, so it stands out from the R.

Writes logo.png (1024 pixels), icon-<size>.png for the window icon, which
the build puts into the program, and the same pictures as icon.ico (the
Windows program and its installer) and icon.icns (a macOS app). Each size
is drawn on its own at four times the size and scaled down, so the
outline keeps its weight in the small ones.

The Windows installer gets pictures in the launcher window's look
(runtime/ui.c), in the sizes Inno Setup asks for at 100, 150, 200 and 250
percent display scaling, since it picks the closest one:
installer-back-*.png, the brown rock behind its pages; installer-side-*.png,
a moss green panel in a gold frame with the logo and the name for its
first and last page; installer-small-*.png, the logo for the corner of
the other pages.

Needs Pillow; only for changing the logo, the build uses the files.
"""
import argparse
import random
from array import array
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

CHECKOUT = Path(__file__).resolve().parent.parent
NUMERAL_FONT = CHECKOUT / "third_party/cinzel/Cinzel-Black.ttf"
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256)
LOGO_SIZE = 1024

GOLD = [(0.0, (255, 248, 170)), (0.3, (255, 216, 64)), (0.68, (242, 152, 22)), (1.0, (176, 76, 6))]
OUTLINE = (52, 24, 4, 255)
NUMERAL_OUTLINE = (30, 13, 2, 255)      # darker than the R's, so the IV stands out on it
SHADOW = (16, 8, 0, 180)
HIGHLIGHT = (255, 255, 230, 190)


def gradient(size, top, bottom):
    """GOLD from row `top` to row `bottom`, as an image of size x size"""
    col = Image.new("RGBA", (1, size))
    for y in range(size):
        f = min(1.0, max(0.0, (y - top) / max(1, bottom - top)))
        for (a, ca), (b, cb) in zip(GOLD, GOLD[1:]):
            if a <= f <= b:
                k = (f - a) / (b - a)
                col.putpixel((0, y), tuple(round(ca[i] + (cb[i] - ca[i]) * k) for i in range(3)) + (255,))
                break
    return col.resize((size, size))


def fitted(path, text, height):
    """the font at the size whose ink of `text` is `height` high, and the ink's box"""
    font = ImageFont.truetype(str(path), 100)
    left, top, right, bottom = font.getbbox(text)
    font = ImageFont.truetype(str(path), round(100 * height / (bottom - top)))
    return font, font.getbbox(text)


def shifted(mask, d):
    """moved right and down by d, without wrapping round the edges"""
    out = Image.new(mask.mode, mask.size, 0)
    out.paste(mask, (d, d))
    return out


def grown(mask, r):
    """everything within about r pixels of the mask"""
    return mask.filter(ImageFilter.BoxBlur(max(1, r))).point(lambda v: 255 if v > 10 else 0)


def lettering(img, glyph, outline, colour, shadow_off, blur, top, bottom, light):
    """gold letters: a shadow, a dark outline, gold from light to orange, a
    thin light edge at the upper left"""
    n = img.size[0]
    img.alpha_composite(Image.composite(Image.new("RGBA", (n, n), SHADOW), Image.new("RGBA", (n, n), (0, 0, 0, 0)),
                                        shifted(outline, shadow_off).filter(ImageFilter.GaussianBlur(blur))))
    img.paste(Image.new("RGBA", (n, n), colour), (0, 0), outline)
    img.paste(gradient(n, top, bottom), (0, 0), glyph)
    img.paste(Image.new("RGBA", (n, n), HIGHLIGHT), (0, 0), ImageChops.subtract(glyph, shifted(glyph, light)))


def draw(font_path, size):
    n = 4 * size
    height = 0.84 * n           # the R's ink: nearly all of the picture
    r_font, r_box = fitted(font_path, "R", height)
    r_org = (0.03 * n - r_box[0], 0.03 * n - r_box[1])
    stroke = max(1, round(height / 40))

    def r_mask(width):
        m = Image.new("L", (n, n), 0)
        ImageDraw.Draw(m).text(r_org, "R", font=r_font, fill=255, stroke_width=width, stroke_fill=255)
        return m

    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    lettering(img, r_mask(0), r_mask(stroke), OUTLINE, max(1, round(height / 30)), height / 70,
              r_org[1] + r_box[1], r_org[1] + r_box[3], max(1, round(height / 110)))
    # The IV over the R's lower right leg, in Roman capitals, since the
    # blackletter's I reads as J. I and V are set on their own with a
    # little air between them, or their serifs run into one block. A V is
    # wider than an I, so the numeral is a little lower than II's.
    iv_height = 0.37 * n
    i_font, i_box = fitted(NUMERAL_FONT, "I", iv_height)
    v_box = i_font.getbbox("V")
    wi, wv = i_box[2] - i_box[0], v_box[2] - v_box[0]
    right, bottom = 0.955 * n, 0.95 * n
    gap = 0.12 * wi
    iv = Image.new("L", (n, n), 0)
    pen = ImageDraw.Draw(iv)
    pen.text((right - wv - v_box[0], bottom - i_box[3]), "V", font=i_font, fill=255)
    pen.text((right - wv - gap - wi - i_box[0], bottom - i_box[3]), "I", font=i_font, fill=255)
    # the shadow as wide as a full outline; the outline itself thinner
    # (60 percent of the R's) and darker, so the IV stays light
    shadow_ring = grown(iv, stroke)
    off = max(1, round(n / 90))
    img.alpha_composite(Image.composite(Image.new("RGBA", (n, n), SHADOW), Image.new("RGBA", (n, n), (0, 0, 0, 0)),
                                        shifted(shadow_ring, off).filter(ImageFilter.GaussianBlur(n / 120))))
    box = iv.getbbox()
    img.paste(Image.new("RGBA", (n, n), NUMERAL_OUTLINE), (0, 0), grown(iv, max(1, round(stroke * 0.6))))
    img.paste(gradient(n, box[1], box[3]), (0, 0), iv)
    img.paste(Image.new("RGBA", (n, n), HIGHLIGHT), (0, 0),
              ImageChops.subtract(iv, shifted(iv, max(1, round(iv_height / 90)))))
    return img.resize((size, size), Image.LANCZOS)


# The launcher's textures (runtime/ui.c): blotches of a few colours, each
# covering the share of the area up to its number
ROCK = [((0x1c, 0x14, 0x0e), 0.10), ((0x2e, 0x22, 0x18), 0.38), ((0x40, 0x31, 0x23), 0.70),
        ((0x55, 0x43, 0x31), 0.92), ((0x6c, 0x58, 0x43), 1.0)]
MOSS = [((0x2c, 0x36, 0x12), 0.12), ((0x41, 0x4e, 0x1b), 0.40), ((0x55, 0x63, 0x25), 0.72),
        ((0x68, 0x76, 0x31), 0.90), ((0x82, 0x8d, 0x47), 0.98), ((0x9c, 0x9f, 0x5c), 1.0)]
FRAME_GOLD = [((0x7a, 0x52, 0x14), 0.15), ((0xa6, 0x76, 0x22), 0.45), ((0xc8, 0x98, 0x34), 0.78),
              ((0xe2, 0xbc, 0x5a), 0.95), ((0xf6, 0xe0, 0x96), 1.0)]
TITLE_TOP, TITLE_BOTTOM, TITLE_OUTLINE = (0xff, 0xf2, 0xb0), (0xc8, 0x82, 0x18), (0x3a, 0x22, 0x06)

# Inno Setup's picture areas at 100, 150, 200 and 250 percent (its help
# for WizardImageFile, WizardSmallImageFile and WizardBackImageFile)
SIDE_SIZES = ((202, 386), (336, 643), (430, 824), (534, 1022))
SMALL_SIZES = (58, 97, 124, 159)
BACK_SIZES = ((596, 432), (994, 720), (1272, 922), (1630, 1148))


def mottled(w, h, grain, shades, seed):
    """Value noise of four octaves cut into the shares of `shades`, as ui.c
    makes it; a coarse grid of random values scaled up smoothly is the
    noise of one octave."""
    rng = random.Random(seed)
    total = [0.0] * (w * h)
    amp, g = 0.5, grain
    for _ in range(4):
        gw, gh = int(w / g) + 3, int(h / g) + 3
        grid = Image.new("F", (gw, gh))
        grid.putdata([rng.random() for _ in range(gw * gh)])
        octave = array("f", grid.resize((w, h), Image.BICUBIC, box=(0, 0, w / g, h / g)).tobytes())
        total = [t + amp * v for t, v in zip(total, octave)]
        amp, g = amp / 2, g / 2
    ranked = sorted(total)
    limits = [ranked[min(len(ranked) - 1, int(share * (len(ranked) - 1)))] for _, share in shades]
    last = len(limits) - 1
    index = Image.new("P", (w, h))
    index.putdata([next((i for i, lim in enumerate(limits) if v <= lim), last) for v in total])
    palette = []
    for colour, _ in shades:
        palette += colour
    index.putpalette(palette)
    return index


def gem(img, cx, cy, r):
    """a blue gem in a gold setting, as on the corners of the game's frames"""
    pen = ImageDraw.Draw(img)
    pen.ellipse((cx - 1.1 * r, cy - 1.1 * r, cx + 1.1 * r, cy + 1.1 * r), fill=(0xc0, 0x8c, 0x2c, 255),
                outline=(0x40, 0x28, 0x08, 255))
    pen.ellipse((cx - 0.8 * r, cy - 0.8 * r, cx + 0.8 * r, cy + 0.8 * r), fill=(0x1c, 0x34, 0xa0, 255))
    pen.ellipse((cx - 0.5 * r, cy - 0.55 * r, cx + 0.15 * r, cy + 0.1 * r), fill=(0x50, 0x80, 0xf0, 255))
    pen.ellipse((cx - 0.45 * r, cy - 0.5 * r, cx - 0.15 * r, cy - 0.2 * r), fill=(0xf0, 0xf4, 0xff, 255))


def title_text(img, text, font, centre_x, top, px):
    """the name in the launcher title's gold: light at the top of the
    letters, deeper below, with a dark outline and a shadow"""
    asc, desc = font.getbbox(text, anchor="ls")[1], font.getbbox(text, anchor="ls")[3]
    baseline = top - asc
    x = round(centre_x - font.getlength(text) / 2)
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).text((x, baseline), text, font=font, fill=255, anchor="ls")
    sh = max(1, round(2 * px))
    img.paste(Image.new("RGBA", img.size, (0x10, 0x08, 0x02, 255)), (0, 0), ImageChops.offset(mask, sh, sh))
    img.paste(Image.new("RGBA", img.size, TITLE_OUTLINE + (255,)), (0, 0), grown(mask, max(1, round(px))))
    shade = Image.new("RGBA", (1, img.size[1]))
    y0, y1 = baseline + asc, baseline + desc
    for y in range(img.size[1]):
        f = min(1.0, max(0.0, (y - y0) / max(1, y1 - y0)))
        shade.putpixel((0, y), tuple(round(TITLE_TOP[i] + (TITLE_BOTTOM[i] - TITLE_TOP[i]) * f)
                                     for i in range(3)) + (255,))
    img.paste(shade.resize(img.size), (0, 0), mask)


def side_image(font_path, w, h):
    """A panel as the launcher draws them: moss green stone in a gold band
    with a dark line on either side and a gem at each corner; the logo in
    it with the name below."""
    px = w / SIDE_SIZES[0][0]                  # one pixel at 100 percent
    img = mottled(w, h, max(1.0, 9.0 * px), ROCK, 41).convert("RGBA")
    m = round(9 * px)                          # rock around the panel, room for the gems
    line, band = max(1, round(px)), max(2, round(5 * px))
    gold = mottled(w, h, max(1.0, 2.0 * px), FRAME_GOLD, 37).convert("RGBA")
    moss = mottled(w, h, max(1.0, 9.0 * px), MOSS, 7).convert("RGBA")
    pen = ImageDraw.Draw(img)
    pen.rectangle((m, m, w - m - 1, h - m - 1), fill=(0x22, 0x16, 0x06, 255))
    g = (m + line, m + line, w - m - line, h - m - line)
    img.paste(gold.crop(g), g[:2])
    f = (g[0] + band, g[1] + band, g[2] - band, g[3] - band)
    pen.rectangle((f[0] - line, f[1] - line, f[2] + line - 1, f[3] + line - 1), fill=(0x4a, 0x30, 0x08, 255))
    img.paste(moss.crop(f), f[:2])
    r = 7 * px
    for cx, cy in ((g[0] + 2 * px, g[1] + 2 * px), (g[2] - 2 * px, g[1] + 2 * px),
                   (g[0] + 2 * px, g[3] - 2 * px), (g[2] - 2 * px, g[3] - 2 * px)):
        gem(img, cx, cy, r)
    size = round(0.62 * w)
    name = "ReSettlered IV"
    font = ImageFont.truetype(str(NUMERAL_FONT), 100)
    font = ImageFont.truetype(str(NUMERAL_FONT), round(100 * 0.74 * w / font.getlength(name)))
    height = font.getbbox(name, anchor="ls")[3] - font.getbbox(name, anchor="ls")[1]
    gap = round(0.04 * h)
    # logo and name together a little above the middle, where the eye
    # takes the middle to be
    y = round((h - (size + gap + height)) * 0.42)
    img.alpha_composite(draw(font_path, size), (round((w - size) / 2), y))
    title_text(img, name, font, w / 2, y + size + gap, px)
    return img.convert("RGB")


def back_image(w, h):
    """the brown rock behind the installer's pages, at the same grain for
    every size"""
    return mottled(w, h, 22.0 * w / BACK_SIZES[0][0], ROCK, 41).convert("RGB")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--font", type=Path,
                    default=CHECKOUT / "third_party/unifrakturcook/UnifrakturCook-Bold.ttf")
    ap.add_argument("--out", type=Path, default=CHECKOUT / "assets")
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    logo = draw(args.font, LOGO_SIZE)
    logo.save(args.out / "logo.png", optimize=True)
    icons = {size: draw(args.font, size) for size in ICON_SIZES}
    for size, img in icons.items():
        img.save(args.out / f"icon-{size}.png", optimize=True)
    icons[256].save(args.out / "icon.ico", sizes=[(s, s) for s in ICON_SIZES],
                    append_images=[icons[s] for s in ICON_SIZES if s != 256])
    logo.save(args.out / "icon.icns",
              append_images=[draw(args.font, 512)] + [icons[s] for s in (256, 128, 64, 32, 16)])
    for w, h in SIDE_SIZES:
        side_image(args.font, w, h).save(args.out / f"installer-side-{w}.png", optimize=True)
    for size in SMALL_SIZES:
        draw(args.font, size).save(args.out / f"installer-small-{size}.png", optimize=True)
    for w, h in BACK_SIZES:
        back_image(w, h).save(args.out / f"installer-back-{w}.png", optimize=True)
    print(f"logo.png, {len(ICON_SIZES)} icons, icon.ico, icon.icns and the installer's pictures in {args.out}")


if __name__ == "__main__":
    main()
