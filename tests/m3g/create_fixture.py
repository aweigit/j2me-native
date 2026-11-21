#!/usr/bin/env python3
"""Tiny original JSR-184 1.0 file: compressed AnimationController + user data."""
import struct,zlib
from pathlib import Path
u=lambda n:struct.pack('<I',n)
def obj(kind,data):return bytes([kind])+u(len(data))+data
def section(data,compressed=False):
 body=zlib.compress(data) if compressed else data
 raw=bytes([int(compressed)])+u(len(body)+13)+u(len(data))+body
 return raw+u(zlib.adler32(raw)&0xffffffff)
controller=u(12345)+u(0)+u(1)+u(42)+u(3)+b'abc'+struct.pack('<ffii fi',2,0.75,0,1000,7,10)
content=section(obj(1,controller),True)
def header(total):return section(obj(0,b'\x01\x00\x00'+u(total)+u(len(controller))+b'phoneME TrimUI test\x00'))
signature=b'\xabJSR184\xbb\r\n\x1a\n'
blob=signature+header(len(signature)+len(header(0))+len(content))+content
Path(__file__).with_name('controller.m3g').write_bytes(blob)
