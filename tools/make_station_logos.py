"""Draws the logos of the game's two stations, as SC4Radio-Station names them:
Genesis Wave FM (Region, krgn) and City Hall FM (Mayor, kmay).

Original designs (no game artwork, no trademarks), drawn at 8x and scaled down:
    ui/logos/genesis-wave-fm.png, ui/logos/city-hall-fm.png        96 x 96 (shown pixel for pixel)
    ui/logos/genesis-wave-fm-256.png, ui/logos/city-hall-fm-256.png 256 x 256 (previews, STEX)

Run: python tools/make_station_logos.py  (needs Pillow and the Montserrat font, OFL)
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "ui" / "logos"
S = 768  # drawing size: 8 x 96
FONT = "/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"


def font(size, weight=800):
    f = ImageFont.truetype(FONT, size)
    try:
        f.set_variation_by_axes([weight])
    except Exception:
        pass
    return f


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))


def vertical_gradient(size, stops):
    """stops: [(position 0..1, (r,g,b)), ...]"""
    img = Image.new("RGB", (size, size))
    px = img.load()
    for y in range(size):
        t = y / (size - 1)
        for i in range(len(stops) - 1):
            p0, c0 = stops[i]
            p1, c1 = stops[i + 1]
            if p0 <= t <= p1:
                c = lerp(c0, c1, (t - p0) / (p1 - p0) if p1 > p0 else 0)
                break
        for x in range(size):
            px[x, y] = c
    return img


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, size - 1, size - 1), radius, fill=255)
    return m


def text_block(draw, lines, top, max_width, fill=(255, 255, 255), outline=(20, 30, 60)):
    """Centred lines of text with an outline; each line: (text, size, weight, letter spacing)."""
    y = top
    for text, size, weight, spacing in lines:
        f = font(size, weight)
        widths = [draw.textlength(ch, font=f) for ch in text]
        total = sum(widths) + spacing * (len(text) - 1)
        if total > max_width:  # shrink to fit
            f = font(int(size * max_width / total), weight)
            widths = [draw.textlength(ch, font=f) for ch in text]
            spacing = spacing * max_width / total
            total = sum(widths) + spacing * (len(text) - 1)
        x = (S - total) / 2
        ascent, descent = f.getmetrics()
        for ch, w in zip(text, widths):
            draw.text((x, y), ch, font=f, fill=fill, stroke_width=max(4, size // 14), stroke_fill=outline)
            x += w + spacing
        y += ascent + descent * 0.2
    return y


def finish(img, name):
    OUT.mkdir(parents=True, exist_ok=True)
    framed = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    framed.paste(img.convert("RGBA"), (0, 0), rounded_mask(S, 96))
    # thin light border, like the game's icons
    ImageDraw.Draw(framed).rounded_rectangle((6, 6, S - 7, S - 7), 92, outline=(235, 242, 255, 230), width=12)
    framed.resize((256, 256), Image.LANCZOS).save(OUT / f"{name}-256.png")
    small = framed.resize((96, 96), Image.LANCZOS)
    small = small.filter(ImageFilter.UnsharpMask(radius=0.6, percent=60, threshold=0))
    small.save(OUT / f"{name}.png")
    print("wrote", OUT / f"{name}.png")


def genesis_wave():
    img = vertical_gradient(S, [(0, (22, 48, 112)), (0.42, (40, 120, 190)), (0.6, (250, 186, 110)), (1, (250, 186, 110))])
    d = ImageDraw.Draw(img, "RGBA")
    # rising sun with rays
    cx, cy, r = S // 2, 430, 120
    for k in range(14):
        a = math.pi + k * math.pi / 13
        x1, y1 = cx + math.cos(a) * (r + 25), cy + math.sin(a) * (r + 25)
        x2, y2 = cx + math.cos(a) * (r + 120), cy + math.sin(a) * (r + 120)
        d.line((x1, y1, x2, y2), fill=(255, 225, 140, 150), width=14)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 205, 90))
    d.ellipse((cx - r + 22, cy - r + 22, cx + r - 22, cy + r - 22), fill=(255, 226, 120))

    # layered waves that turn into hills
    def wave(base, amp, freq, phase, color):
        pts = [(0, S)]
        for x in range(0, S + 8, 8):
            pts.append((x, base + amp * math.sin(x / S * freq * 2 * math.pi + phase)))
        pts.append((S, S))
        d.polygon(pts, fill=color)

    wave(450, 34, 1.2, 0.6, (64, 150, 110))     # far hills
    wave(495, 28, 1.8, 2.4, (40, 120, 92))
    wave(540, 22, 2.6, 0.9, (30, 110, 160))     # sea waves
    wave(575, 16, 3.4, 2.0, (24, 86, 140))
    # white crests on the front wave
    for x in range(0, S, 8):
        y = 575 + 16 * math.sin(x / S * 3.4 * 2 * math.pi + 2.0)
        d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=(235, 248, 255, 200))
    # dark band for the name
    d.rectangle((0, 585, S, S), fill=(16, 40, 90, 235))

    text_block(d, [("GENESIS", 150, 900, 6)], 40, S - 90, outline=(16, 36, 84))
    text_block(d, [("WAVE", 150, 900, 10)], 190, S - 230, outline=(16, 36, 84))
    text_block(d, [("FM", 120, 800, 14)], 600, S - 300, fill=(255, 214, 102), outline=(10, 24, 60))
    return img


def city_hall():
    img = vertical_gradient(S, [(0, (20, 34, 86)), (0.55, (44, 90, 168)), (1, (90, 150, 214))]).convert("RGBA")
    gold, gold_dark, stone = (248, 200, 82), (196, 140, 40), (240, 236, 222)
    shade = (196, 192, 180)

    # The town hall with its antenna, drawn full size on its own layer, then scaled
    # into the space between the name and the FM band.
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer, "RGBA")
    ax, top = S // 2, 236
    for i, rr in enumerate((40, 70, 100)):
        alpha = 235 - i * 55
        for start, end in ((200, 250), (290, 340)):
            d.arc((ax - rr, top - rr, ax + rr, top + rr), start, end, fill=(255, 226, 120, alpha), width=18)
    d.line((ax, top, ax, 300), fill=gold, width=16)
    d.ellipse((ax - 18, top - 18, ax + 18, top + 18), fill=(255, 226, 120))
    d.pieslice((ax - 120, 300, ax + 120, 540), 180, 360, fill=gold)
    d.pieslice((ax - 120, 300, ax + 120, 540), 180, 225, fill=gold_dark)
    d.rectangle((ax - 140, 410, ax + 140, 436), fill=stone)
    d.rectangle((ax - 128, 420, ax + 128, 436), fill=shade)
    d.polygon([(130, 520), (S - 130, 520), (ax, 446)], fill=stone)
    d.polygon([(170, 512), (S - 170, 512), (ax, 464)], fill=shade)
    d.rectangle((120, 520, S - 120, 546), fill=stone)
    left, right, n = 160, S - 160, 6
    step = (right - left) / (n - 1)
    for i in range(n):
        x = left + i * step
        d.rectangle((x - 18, 546, x + 18, 650), fill=stone)
        d.rectangle((x + 6, 546, x + 18, 650), fill=shade)
    d.rectangle((140, 650, S - 140, 666), fill=stone)
    d.rectangle((110, 666, S - 110, 690), fill=shade)
    # building spans y 130..690 here; fit it into y 180..585
    box = layer.crop((0, 130, S, 690))
    k = (585 - 180) / box.height
    box = box.resize((int(S * k), int(box.height * k)), Image.LANCZOS)
    img.alpha_composite(box, ((S - box.width) // 2, 180))

    d = ImageDraw.Draw(img, "RGBA")
    d.rectangle((0, 585, S, S), fill=(16, 32, 80, 235))
    text_block(d, [("CITY HALL", 150, 900, 6)], 34, S - 70, outline=(14, 26, 70))
    text_block(d, [("FM", 120, 800, 14)], 600, S - 300, fill=gold, outline=(10, 22, 60))
    return img


if __name__ == "__main__":
    finish(genesis_wave(), "genesis-wave-fm")
    finish(city_hall(), "city-hall-fm")
