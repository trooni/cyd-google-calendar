#!/usr/bin/env python3
"""Convert an image to an LVGL v9 RGB565 C array (a lv_image_dsc_t).

Usage:
    python tools/conv.py [INPUT] [OUT_C] [VAR_NAME] [MAX_PX]

Defaults: tools/frog.jpg -> src/pepe_img.c, var `pepe_img`, max 150 px.
Run it via Docker so you don't need a local Python/Pillow:

    docker run --rm -v "$PWD:/work" -w /work python:3-slim \
      bash -c "pip install -q pillow && python tools/conv.py"

The output is gitignored (it may contain third-party artwork).
"""
import sys
from PIL import Image

inp = sys.argv[1] if len(sys.argv) > 1 else "tools/frog.jpg"
out_c = sys.argv[2] if len(sys.argv) > 2 else "src/pepe_img.c"
var = sys.argv[3] if len(sys.argv) > 3 else "pepe_img"
maxpx = int(sys.argv[4]) if len(sys.argv) > 4 else 150

im = Image.open(inp).convert("RGB")
im.thumbnail((maxpx, maxpx))
w, h = im.size
px = im.load()

data = []
for y in range(h):
    for x in range(w):
        r, g, b = px[x, y]
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        data.append(v & 0xFF)         # little-endian RGB565
        data.append((v >> 8) & 0xFF)

with open(out_c, "w") as f:
    f.write('#include "lvgl.h"\n\n')
    f.write("static const uint8_t %s_map[] = {\n" % var)
    for i in range(0, len(data), 16):
        f.write(",".join(str(b) for b in data[i:i + 16]) + ",\n")
    f.write("};\n\n")
    f.write("const lv_image_dsc_t %s = {\n" % var)
    f.write("  .header.magic = LV_IMAGE_HEADER_MAGIC,\n")
    f.write("  .header.cf = LV_COLOR_FORMAT_RGB565,\n")
    f.write("  .header.flags = 0,\n")
    f.write("  .header.w = %d,\n" % w)
    f.write("  .header.h = %d,\n" % h)
    f.write("  .header.stride = %d,\n" % (w * 2))
    f.write("  .data_size = %d,\n" % (w * h * 2))
    f.write("  .data = %s_map,\n" % var)
    f.write("};\n")

out_h = out_c[:-2] + ".h"
with open(out_h, "w") as f:
    f.write("#pragma once\n#include \"lvgl.h\"\n")
    f.write("extern const lv_image_dsc_t %s;\n" % var)

print("OK %dx%d -> %s (%d bytes)" % (w, h, out_c, len(data)))
