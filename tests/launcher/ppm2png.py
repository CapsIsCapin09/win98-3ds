#!/usr/bin/env python3
"""ppm2png.py IN.ppm OUT.png [SCALE] - converts the harness frames for viewing."""
import struct, sys, zlib
src, dst = sys.argv[1], sys.argv[2]
scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
data = open(src, 'rb').read()
header, pixels = data.split(b'\n', 1)
_, w, h, _ = header.split()
w, h = int(w), int(h)
rows = []
for y in range(h):
    row = pixels[y * w * 3:(y + 1) * w * 3]
    row = b''.join(row[i:i + 3] * scale for i in range(0, len(row), 3))
    rows += [b'\x00' + row] * scale
def chunk(t, d):
    return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w * scale, h * scale, 8, 2, 0, 0, 0))
png += chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b'')
open(dst, 'wb').write(png)
