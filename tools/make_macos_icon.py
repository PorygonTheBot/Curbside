#!/usr/bin/env python3
"""Generate res/Curbside.icns (macOS app icon) from the same shapes as
tools/make_icon.py. Needs Pillow, no iconutil required: writes the icns
container directly."""
import pathlib
import struct
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_icon import icon  # noqa: E402  (shares the artwork)

# icns entries: (type, pixel size)
SIZES = [(b"icp4", 16), (b"icp5", 32), (b"icp6", 64), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512), (b"ic10", 1024)]

img = icon()
out = pathlib.Path(__file__).resolve().parent.parent / "res" / "Curbside.icns"
entries = b""
for kind, size in SIZES:
    resized = img.resize((size, size))
    import io
    buf = io.BytesIO()
    resized.save(buf, format="PNG")
    data = buf.getvalue()
    entries += kind + struct.pack(">I", len(data) + 8) + data

with open(out, "wb") as f:
    f.write(b"icns" + struct.pack(">I", len(entries) + 8) + entries)
print("wrote", out)
