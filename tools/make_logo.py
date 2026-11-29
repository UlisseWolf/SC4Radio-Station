"""Draws the SC4Radio-Station logo for the STEX page and the README.

Writes docs/logo.png (1200 x 900, the main image) and docs/logo-square.png (800 x 800).
Run: python tools/make_logo.py  (needs Pillow and the DejaVu fonts)
"""
import math
import random
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT_DIR = "/usr/share/fonts/truetype/dejavu/"
SS = 2  # supersampling

NAVY_TOP = (34, 44, 70)
NAVY_BOTTOM = (63, 73, 103)
PLATE = (52, 66, 96)
PLATE_BORDER = (24, 32, 52)
GLYPH = (226, 238, 232)
ACCENT = (156, 178, 194)
WARM = (255, 196, 92)


def font(bold, size):
    return ImageFont.truetype(FONT_DIR + ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"), size * SS)


def gradient(w, h):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / (h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(NAVY_TOP, NAVY_BOTTOM)))
    return im


def skyline(w, h, base, seed=7):
    """Generic city silhouette with a few lit windows (no real city)."""
    rnd = random.Random(seed)
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for depth, (color, hmin, hmax) in enumerate([((44, 56, 84, 255), .10, .30), ((28, 36, 58, 255), .06, .22)]):
        x = -rnd.randint(0, 40 * SS)
        while x < w:
            bw = rnd.randint(28, 70) * SS
            bh = int(h * rnd.uniform(hmin, hmax))
            top = base - bh
            d.rectangle([x, top, x + bw, base], fill=color)
            if rnd.random() < .25:  # antenna
                d.line([x + bw // 2, top, x + bw // 2, top - rnd.randint(12, 30) * SS], fill=color, width=2 * SS)
            if depth == 1:
                for wy in range(top + 8 * SS, base - 6 * SS, 14 * SS):
                    for wx in range(x + 6 * SS, x + bw - 8 * SS, 12 * SS):
                        if rnd.random() < .18:
                            d.rectangle([wx, wy, wx + 4 * SS, wy + 6 * SS], fill=WARM + (200,))
            x += bw + rnd.randint(2, 10) * SS
    d.rectangle([0, base, w, h], fill=(22, 28, 46, 255))
    return layer


def emblem(size):
    """The radio button glyph of the plugin (tools/make_icon.py), drawn large, with sound waves."""
    s = size
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    def r(v):
        return v * s / 40

    d.rounded_rectangle([r(1), r(1), r(39), r(39)], radius=r(8), fill=PLATE_BORDER)
    d.rounded_rectangle([r(2.2), r(2.2), r(37.8), r(37.8)], radius=r(7), fill=PLATE)
    light = tuple(min(255, c + 22) for c in PLATE)
    d.rounded_rectangle([r(4), r(4), r(36), r(19)], radius=r(6), fill=light)
    d.rounded_rectangle([r(4), r(12), r(36), r(36)], radius=r(6), fill=PLATE)
    g = GLYPH
    d.line([r(14), r(15), r(25), r(7)], fill=g, width=int(r(1.8)))
    d.ellipse([r(23.6), r(5.6), r(27), r(9)], fill=WARM)
    d.rounded_rectangle([r(8), r(14), r(32), r(32)], radius=r(3), outline=g, width=int(r(2)))
    d.ellipse([r(11.5), r(18), r(21.5), r(28)], outline=g, width=int(r(1.8)))
    d.ellipse([r(15), r(21.5), r(18), r(24.5)], fill=g)
    d.rectangle([r(24), r(18.5), r(29), r(20.5)], fill=WARM)
    d.ellipse([r(24), r(23), r(29), r(28)], outline=g, width=int(r(1.6)))
    return im


def waves(d, cx, cy, radius, color, count=3, gap=None, width=None, start=-40, end=40):
    gap = gap or radius * .28
    width = width or max(2, int(radius * .07))
    for i in range(count):
        rr = radius + i * gap
        alpha = 255 - i * 70
        d.arc([cx - rr, cy - rr, cx + rr, cy + rr], start=start, end=end, fill=color + (alpha,), width=width)


def shadow(layer, pad, blur):
    """Blurred shadow of a layer, padded so that the blur is not cut at the edges."""
    w, h = layer.size
    a = Image.new("L", (w + 2 * pad, h + 2 * pad), 0)
    a.paste(layer.split()[3].point(lambda v: int(v * .55)), (pad, pad))
    black = Image.new("RGBA", a.size, (0, 0, 0, 255))
    black.putalpha(a.filter(ImageFilter.GaussianBlur(blur)))
    return black


def compose(w, h, square=False):
    W, H = w * SS, h * SS
    im = gradient(W, H).convert("RGBA")
    # Soft glow behind the emblem
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gx, gy = (W // 2, int(H * .32)) if square else (int(W * .24), int(H * .40))
    gr = int(min(W, H) * (.36 if square else .34))
    gd.ellipse([gx - gr, gy - gr, gx + gr, gy + gr], fill=ACCENT + (70,))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(70 * SS)))

    im.alpha_composite(skyline(W, H, int(H * .9)))

    # Emblem with shadow and sound waves
    es = int(min(W, H) * (.32 if square else .32))
    em = emblem(es)
    ex, ey = gx - es // 2, gy - es // 2
    pad = 40 * SS
    im.alpha_composite(shadow(em, pad, 14 * SS), (ex + 8 * SS - pad, ey + 14 * SS - pad))
    im.alpha_composite(em, (ex, ey))
    wl = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    wd = ImageDraw.Draw(wl)
    waves(wd, gx, gy, es * .64, GLYPH, gap=es * .16, width=int(es * .028))
    waves(wd, gx, gy, es * .64, GLYPH, gap=es * .16, width=int(es * .028), start=140, end=220)
    im.alpha_composite(wl)

    d = ImageDraw.Draw(im)
    if square:
        cx = W // 2
        title_y = int(H * .66)
        d.text((cx, title_y), "SC4Radio-Station", font=font(True, 62), fill=(255, 255, 255), anchor="ms")
        d.text((cx, title_y + 48 * SS), "Your station. Your music.", font=font(False, 30), fill=ACCENT, anchor="ms")
        d.text((cx, int(H * .955)), "for SimCity 4  ·  v1.0.0", font=font(False, 20), fill=(200, 210, 220),
               anchor="ms")
    else:
        tx = int(W * .49)
        top = int(H * .27)
        d.text((tx, top), "SC4", font=font(True, 50), fill=ACCENT, anchor="ls")
        d.text((tx, top + 76 * SS), "Radio-Station", font=font(True, 66), fill=(255, 255, 255), anchor="ls")
        d.line([tx, top + 102 * SS, tx + 500 * SS, top + 102 * SS], fill=WARM, width=4 * SS)
        y = top + 150 * SS
        for line in ["Pick the radio station you want", "and add your own music,", "one folder per station."]:
            d.text((tx, y), line, font=font(False, 30), fill=(222, 232, 227), anchor="ls")
            y += 44 * SS
        # Feature chips
        cy = y + 20 * SS
        cxp = tx
        chips = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        cd = ImageDraw.Draw(chips)
        for chip in ["Custom stations", "Logos", "Album order"]:
            f = font(True, 19)
            tw = d.textlength(chip, font=f)
            cd.rounded_rectangle([cxp, cy, cxp + tw + 28 * SS, cy + 38 * SS], radius=19 * SS, fill=(22, 28, 46, 200),
                                 outline=ACCENT + (255,), width=2 * SS)
            cd.text((cxp + 14 * SS, cy + 19 * SS), chip, font=f, fill=(255, 255, 255, 255), anchor="lm")
            cxp += tw + 40 * SS
        im.alpha_composite(chips)
        d = ImageDraw.Draw(im)
        d.text((W - 36 * SS, H - 26 * SS), "DLL plugin for SimCity 4 Deluxe / Rush Hour 1.1.641  ·  v1.0.0",
               font=font(False, 18), fill=(200, 210, 220), anchor="rs")
    return im.resize((w, h), Image.LANCZOS).convert("RGB")


if __name__ == "__main__":
    out = ROOT / "docs"
    out.mkdir(exist_ok=True)
    compose(1200, 900).save(out / "logo.png", optimize=True)
    compose(800, 800, square=True).save(out / "logo-square.png", optimize=True)
    print("wrote", out / "logo.png", out / "logo-square.png")
