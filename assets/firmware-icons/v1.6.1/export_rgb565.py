#!/usr/bin/env python3
"""Reconstruct RGB565 arrays from the exact published PNGs (requires Pillow)."""
from pathlib import Path
from PIL import Image
for path in sorted(Path(__file__).parent.glob('*.png')):
    with Image.open(path) as im:
        vals = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r,g,b in im.convert('RGB').getdata()]
    print(path.name)
    for i in range(0,len(vals),12):
        print('  ' + ', '.join(f'0x{v:04x}' for v in vals[i:i+12]) + ',')
