#!/bin/sh
# Renders the SWR screen from the real firmware drawing code to docs/images/nanovna-swr-screen.png
set -e
cd "$(dirname "$0")/../.."
B=build/render_screen; mkdir -p "$B"
sed 's|#include "../nanovna.h"||' fonts/Font6x10.c > "$B/font6x10.c"
gcc -std=gnu99 -O1 -w -I"$B" -I. -o "$B/render" tools/render_screen/render.c -lm
"$B/render" "$B/screen.ppm"
python3 - "$B/screen.ppm" docs/images/nanovna-swr-screen.png <<'PY'
import sys
from PIL import Image, ImageDraw
scr = Image.open(sys.argv[1]).convert('RGBA').resize((640, 480), Image.NEAREST)
pad = 22; W, H = 640 + pad*2, 480 + pad*2
img = Image.new('RGBA', (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rounded_rectangle([0, 0, W-1, H-1], radius=26, fill=(38, 40, 44, 255), outline=(70, 72, 78, 255), width=2)
d.rectangle([pad-2, pad-2, pad+641, pad+481], fill=(10, 10, 10, 255))
img.paste(scr, (pad, pad))
img.save(sys.argv[2])
PY
echo "wrote docs/images/nanovna-swr-screen.png"
