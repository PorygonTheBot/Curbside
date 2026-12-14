#!/usr/bin/env python3
"""Draw res/curbside.ico (Windows app icon) from shapes. Needs Pillow."""
import pathlib
from PIL import Image, ImageDraw

S = 1024  # draw large, downsample for clean edges


def icon():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((32, 32, S - 32, S - 32), radius=180, fill=(30, 31, 38, 255))
    # Curb: alternating yellow and black blocks along the bottom edge.
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle((32, 32, S - 32, S - 32), radius=180, fill=255)
    curb = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    c = ImageDraw.Draw(curb)
    for i in range(-2, 8):
        x = i * 160
        c.polygon([(x, S), (x + 80, S - 230), (x + 160, S - 230), (x + 80, S)],
                  fill=(247, 196, 30, 255) if i % 2 == 0 else (14, 14, 16, 255))
    img.paste(curb, (0, 0), Image.composite(curb, Image.new("RGBA", (S, S)), mask).split()[3])
    # A bold taxi-yellow C.
    ring = (190, 120, S - 190, S - 300)
    d.ellipse(ring, fill=(247, 196, 30, 255))
    inset = 140
    d.ellipse((ring[0] + inset, ring[1] + inset, ring[2] - inset, ring[3] - inset), fill=(30, 31, 38, 255))
    cx, cy = (ring[0] + ring[2]) / 2, (ring[1] + ring[3]) / 2
    d.polygon([(cx, cy), (ring[2] + 4, cy - 150), (ring[2] + 4, cy + 150)], fill=(30, 31, 38, 255))
    return img


out = pathlib.Path(__file__).resolve().parent.parent / "res" / "curbside.ico"
icon().save(out, sizes=[(256, 256), (64, 64), (48, 48), (32, 32), (16, 16)])
print("wrote", out)
