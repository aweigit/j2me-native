#!/usr/bin/env python3
"""Convert SDL's 32-bit ARGB8888 BMP capture to PNG using the standard library."""
import struct
import sys
import zlib
from pathlib import Path
raw = Path(sys.argv[1]).read_bytes()
offset = struct.unpack_from('<I', raw, 10)[0]
width, height = struct.unpack_from('<ii', raw, 18)
bpp = struct.unpack_from('<H', raw, 28)[0]
if raw[:2] != b'BM' or bpp != 32 or width <= 0 or not height:
    raise SystemExit('Expected 32-bit SDL BMP')
rows = []
for y in range(abs(height)):
    row_y = abs(height)-1-y if height > 0 else y
    row = raw[offset+row_y*width*4:offset+(row_y+1)*width*4]
    rgb = bytearray(width*3)
    rgb[0::3], rgb[1::3], rgb[2::3] = row[2::4], row[1::4], row[0::4]
    rows.append(b'\0'+rgb)
def chunk(kind, content):
    return struct.pack('>I',len(content))+kind+content+struct.pack('>I',zlib.crc32(kind+content)&0xffffffff)
png = b'\x89PNG\r\n\x1a\n'
png += chunk(b'IHDR',struct.pack('>IIBBBBB',width,abs(height),8,2,0,0,0))
png += chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b'')
Path(sys.argv[2]).write_bytes(png)
