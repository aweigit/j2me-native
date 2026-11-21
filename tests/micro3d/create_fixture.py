#!/usr/bin/env python3
"""Original test assets for the open MBAC v3/MTRA v3 and indexed BMP formats."""
from pathlib import Path
import struct
p=Path(__file__).parent
matrix=[4096,0,0,0,0,4096,0,0,0,0,4096,0]
header=b'MB\x03\x00'+struct.pack('<4H',3,1,0,1)
vertices=struct.pack('<9h',-40,-40,100,40,-40,100,0,40,100)
poly=struct.pack('<4H',4,0,1,2)+bytes([0,0,1,0,0,1])
bone=struct.pack('<Hh12h',3,-1,*matrix)
(p/'triangle.mbac').write_bytes(header+vertices+poly+bone)
# One constant translated bone, with two timeline frames.
translated=matrix[:];translated[3]=20
mtra=b'MT\x03\x00'+struct.pack('<2H8HI',1,1,1,0,0,0,0,0,0,0,27)+struct.pack('<H',2)+b'\x00'+struct.pack('<12h',*translated)
(p/'move.mtra').write_bytes(mtra)
palette=bytes(4)+bytes([0,0,255,0])+bytes(254*4)
raster=bytes([1,1,0,0])*2
size=54+len(palette)+len(raster)
bmp=b'BM'+struct.pack('<IHHI',size,0,0,1078)+struct.pack('<IiiHHIIiiII',40,2,2,1,8,0,len(raster),0,0,256,0)+palette+raster
(p/'red.bmp').write_bytes(bmp)

# Transparent palette index 0 and a model that enables its color key.
transparent=bytearray(bmp);transparent[1078:]=bytes(len(raster));(p/'transparent.bmp').write_bytes(transparent)
(p/'triangle-alpha.mbac').write_bytes(header+vertices+struct.pack('<4H',6,0,1,2)+bytes([0,0,1,0,0,1])+bone)
