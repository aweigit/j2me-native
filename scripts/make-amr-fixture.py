#!/usr/bin/env python3
"""Generate an original 440 Hz AMR-NB fixture; requires host libopencore-amrnb."""
import ctypes as c
import math
from pathlib import Path

lib = c.CDLL('libopencore-amrnb.so.0')
lib.Encoder_Interface_init.argtypes = [c.c_int]
lib.Encoder_Interface_init.restype = c.c_void_p
lib.Encoder_Interface_Encode.argtypes = [c.c_void_p, c.c_int, c.POINTER(c.c_short), c.POINTER(c.c_ubyte), c.c_int]
lib.Encoder_Interface_exit.argtypes = [c.c_void_p]
state = lib.Encoder_Interface_init(0)
assert state
data = bytearray(b'#!AMR\n')
try:
    for frame in range(50):
        pcm = (c.c_short * 160)(*(int(8000 * math.sin(2 * math.pi * 440 * (frame * 160 + i) / 8000)) for i in range(160)))
        encoded = (c.c_ubyte * 32)()
        size = lib.Encoder_Interface_Encode(state, frame % 8, pcm, encoded, 0)
        assert 0 < size <= 32
        data.extend(bytes(encoded[:size]))
finally:
    lib.Encoder_Interface_exit(state)
path = Path(__file__).resolve().parents[1] / 'tests/audio/tone.amr'
path.write_bytes(data)
print('AMR fixture:', path, len(data), 'bytes, all 8 speech modes, 1 second')
