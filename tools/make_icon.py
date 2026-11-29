"""Draws ui/RadioIcon.png, the button that opens the Radio Station dialog.

SimCity 4 button images are horizontal strips of 4 frames, left to right:
disabled, normal, pressed, highlighted (mouse over) - the same layout as the
game's toolbar icons (e.g. Audio Options, SimCity_1.dat 0x46A006B0/0x1441631B).
Run: python tools/make_icon.py  (needs Pillow)
"""
from pathlib import Path
from PIL import Image, ImageDraw

SIZE = 40          # frame size in pixels
SCALE = 4          # supersampling for smooth edges

# (plate, border, glyph, offset) per state; colours from the game's UI palette
STATES = [
    ((120, 124, 130), (90, 94, 100), (170, 172, 176), 0),   # disabled
    ((52, 66, 96), (24, 32, 52), (210, 228, 220), 0),       # normal
    ((33, 43, 68), (14, 20, 36), (255, 255, 255), 1),       # pressed
    ((76, 96, 134), (34, 46, 72), (255, 255, 255), 0),      # highlighted
]


def frame(plate, border, glyph, offset):
    s = SIZE * SCALE
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    def r(v):
        return int(v * SCALE)

    # Rounded plate with a soft top highlight
    d.rounded_rectangle([r(1), r(1), r(39), r(39)], radius=r(8), fill=border)
    d.rounded_rectangle([r(2.5), r(2.5), r(37.5), r(37.5)], radius=r(7), fill=plate)
    light = tuple(min(255, c + 22) for c in plate) + (255,)
    d.rounded_rectangle([r(4), r(4), r(36), r(19)], radius=r(6), fill=light)
    d.rounded_rectangle([r(4), r(12), r(36), r(36)], radius=r(6), fill=plate)

    o = offset
    # Antenna
    d.line([r(14 + o), r(15 + o), r(25 + o), r(7 + o)], fill=glyph, width=r(1.8))
    d.ellipse([r(23.6 + o), r(5.6 + o), r(27 + o), r(9 + o)], fill=glyph)
    # Radio body (outline)
    d.rounded_rectangle([r(8 + o), r(14 + o), r(32 + o), r(32 + o)], radius=r(3), outline=glyph, width=r(2))
    # Speaker grille
    d.ellipse([r(11.5 + o), r(18 + o), r(21.5 + o), r(28 + o)], outline=glyph, width=r(1.8))
    d.ellipse([r(15 + o), r(21.5 + o), r(18 + o), r(24.5 + o)], fill=glyph)
    # Tuning dial and buttons
    d.rectangle([r(24 + o), r(18.5 + o), r(29 + o), r(20.5 + o)], fill=glyph)
    d.ellipse([r(24 + o), r(23 + o), r(29 + o), r(28 + o)], outline=glyph, width=r(1.6))
    return im.resize((SIZE, SIZE), Image.LANCZOS)


if __name__ == "__main__":
    strip = Image.new("RGBA", (SIZE * len(STATES), SIZE), (0, 0, 0, 0))
    for i, state in enumerate(STATES):
        strip.paste(frame(*state), (i * SIZE, 0))
    path = Path(__file__).resolve().parent.parent / "ui" / "RadioIcon.png"
    strip.save(path, optimize=True)
    print("wrote", path, strip.size)
