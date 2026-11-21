package pm.micro3d;
public final class FloatBuffer extends Buffer {
 FloatBuffer(byte[] data,int base,int capacity){super(data,base,capacity,4);}
 public static FloatBuffer allocateDirect(int n){if(n<0)throw new IllegalArgumentException();return new FloatBuffer(new byte[n*4],0,n);}
 public static FloatBuffer allocate(int n){return allocateDirect(n);}
 public FloatBuffer rewind(){pos=0;return this;}public FloatBuffer clear(){pos=0;lim=cap;return this;}
 public FloatBuffer position(int n){if(n<0||n>lim)throw new IllegalArgumentException();pos=n;return this;}
 public FloatBuffer limit(int n){if(n<0||n>cap)throw new IllegalArgumentException();lim=n;if(pos>n)pos=n;return this;}
 public FloatBuffer duplicate(){FloatBuffer b=new FloatBuffer(data,base,cap);b.pos=pos;b.lim=lim;b.little=little;return b;}
 public FloatBuffer asReadOnlyBuffer(){return duplicate();}
 public float get(int i){return Float.intBitsToFloat(read32(at(i)));}public float get(){return get(pos++);}
 public FloatBuffer get(float[] a){return get(a,0,a.length);}public FloatBuffer get(float[] a,int off,int n){for(int i=0;i<n;i++)a[off+i]=get();return this;}
 public FloatBuffer put(int i,float v){write32(at(i),Float.floatToIntBits(v));return this;}public FloatBuffer put(float v){return put(pos++,v);}
 public FloatBuffer put(float[] a){return put(a,0,a.length);}public FloatBuffer put(float[] a,int off,int n){for(int i=0;i<n;i++)put(a[off+i]);return this;}
 public FloatBuffer put(FloatBuffer b){if(b==this)throw new IllegalArgumentException();while(b.hasRemaining())put(b.get());return this;}
}
