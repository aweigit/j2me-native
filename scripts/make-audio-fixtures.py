#!/usr/bin/env python3
"""Generate original WAV/MIDI/OGG test sounds; encode MP3 with libmp3lame."""
import array, ctypes, math, pathlib, struct, wave
root=pathlib.Path(__file__).resolve().parent.parent
out=root/'tests/audio';out.mkdir(exist_ok=True)
samples=array.array('h',(int(8000*math.sin(2*math.pi*440*i/22050)) for i in range(22050)))
with wave.open(str(out/'tone.wav'),'wb') as f:f.setparams((1,2,22050,0,'NONE',''));f.writeframes(samples.tobytes())
# Format 0, 120 BPM, 96 ticks/quarter, piano C-E-G, plus percussion.
track=bytes.fromhex('00ff510307a12000c00000992360813089230000903c648130803c0000904064813080400000904364813080430000ff2f00')
(out/'tone.mid').write_bytes(b'MThd'+struct.pack('>IHHH',6,0,1,96)+b'MTrk'+struct.pack('>I',len(track))+track)
class Info(ctypes.Structure):_fields_=[('frames',ctypes.c_int64),('samplerate',ctypes.c_int),('channels',ctypes.c_int),('format',ctypes.c_int),('sections',ctypes.c_int),('seekable',ctypes.c_int)]
sf=ctypes.CDLL('libsndfile.so.1');sf.sf_open.argtypes=[ctypes.c_char_p,ctypes.c_int,ctypes.POINTER(Info)];sf.sf_open.restype=ctypes.c_void_p
sf.sf_write_short.argtypes=[ctypes.c_void_p,ctypes.POINTER(ctypes.c_short),ctypes.c_int64];sf.sf_write_short.restype=ctypes.c_int64
sf.sf_close.argtypes=[ctypes.c_void_p]
info=Info(0,22050,1,0x200060,0,0);handle=sf.sf_open(str(out/'tone.ogg').encode(),0x20,ctypes.byref(info));assert handle
buf=(ctypes.c_short*len(samples)).from_buffer(samples);assert sf.sf_write_short(handle,buf,len(samples))==len(samples);sf.sf_close(handle)
lame=ctypes.CDLL(str(root/'tools/audio/usr/lib/x86_64-linux-gnu/libmp3lame.so.0'))
lame.lame_init.restype=ctypes.c_void_p
handle=lame.lame_init();assert handle
for name,value in [('lame_set_in_samplerate',22050),('lame_set_num_channels',1),('lame_set_brate',64),('lame_set_quality',2)]:
 fn=getattr(lame,name);fn.argtypes=[ctypes.c_void_p,ctypes.c_int];assert fn(handle,value)==0
lame.lame_init_params.argtypes=[ctypes.c_void_p];assert lame.lame_init_params(handle)==0
lame.lame_encode_buffer.argtypes=[ctypes.c_void_p,ctypes.POINTER(ctypes.c_short),ctypes.POINTER(ctypes.c_short),ctypes.c_int,ctypes.c_void_p,ctypes.c_int]
lame.lame_encode_flush.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int]
encoded=ctypes.create_string_buffer(40000)
n=lame.lame_encode_buffer(handle,buf,buf,len(samples),encoded,len(encoded));assert n>0
mp3=encoded.raw[:n];n=lame.lame_encode_flush(handle,encoded,len(encoded));assert n>=0
(out/'tone.mp3').write_bytes(mp3+encoded.raw[:n]);lame.lame_close.argtypes=[ctypes.c_void_p];lame.lame_close(handle)
print('Fixtures:',*[p.name for p in out.iterdir()])
