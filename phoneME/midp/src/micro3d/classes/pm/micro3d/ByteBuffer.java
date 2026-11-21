package pm.micro3d;
public final class ByteBuffer extends Buffer {
 ByteBuffer(byte[] data,int base,int capacity){super(data,base,capacity,1);}
 public static ByteBuffer allocateDirect(int n){if(n<0)throw new IllegalArgumentException();return new ByteBuffer(new byte[n*1],0,n);}
 public static ByteBuffer allocate(int n){return allocateDirect(n);}
 public ByteBuffer rewind(){pos=0;return this;}public ByteBuffer clear(){pos=0;lim=cap;return this;}
 public ByteBuffer position(int n){if(n<0||n>lim)throw new IllegalArgumentException();pos=n;return this;}
 public ByteBuffer limit(int n){if(n<0||n>cap)throw new IllegalArgumentException();lim=n;if(pos>n)pos=n;return this;}
 public ByteBuffer duplicate(){ByteBuffer b=new ByteBuffer(data,base,cap);b.pos=pos;b.lim=lim;b.little=little;return b;}
 public ByteBuffer asReadOnlyBuffer(){return duplicate();}
 public byte get(int i){return data[at(i)];}public byte get(){return get(pos++);}
 public ByteBuffer get(byte[] a){return get(a,0,a.length);}public ByteBuffer get(byte[] a,int off,int n){for(int i=0;i<n;i++)a[off+i]=get();return this;}
 public ByteBuffer put(int i,byte v){data[at(i)]=v;return this;}public ByteBuffer put(byte v){return put(pos++,v);}
 public ByteBuffer put(byte[] a){return put(a,0,a.length);}public ByteBuffer put(byte[] a,int off,int n){for(int i=0;i<n;i++)put(a[off+i]);return this;}
 public ByteBuffer put(ByteBuffer b){if(b==this)throw new IllegalArgumentException();while(b.hasRemaining())put(b.get());return this;}
public ByteBuffer order(ByteOrder order){little=order==ByteOrder.LITTLE_ENDIAN;return this;}
 public IntBuffer asIntBuffer(){IntBuffer b=new IntBuffer(data,byteOffset(),remaining()/4);b.little=little;return b;}
 public FloatBuffer asFloatBuffer(){FloatBuffer b=new FloatBuffer(data,byteOffset(),remaining()/4);b.little=little;return b;}
 public ShortBuffer asShortBuffer(){ShortBuffer b=new ShortBuffer(data,byteOffset(),remaining()/2);b.little=little;return b;}
 public ByteBuffer putInt(int v){write32(base+pos,v);pos+=4;return this;}
 public ByteBuffer putFloat(float v){return putInt(Float.floatToIntBits(v));}
 public static ByteBuffer wrap(byte[] a){return new ByteBuffer(a,0,a.length);}
}
