package pm.micro3d;
public final class IntBuffer extends Buffer {
 IntBuffer(byte[] data,int base,int capacity){super(data,base,capacity,4);}
 public static IntBuffer allocateDirect(int n){if(n<0)throw new IllegalArgumentException();return new IntBuffer(new byte[n*4],0,n);}
 public static IntBuffer allocate(int n){return allocateDirect(n);}
 public IntBuffer rewind(){pos=0;return this;}public IntBuffer clear(){pos=0;lim=cap;return this;}
 public IntBuffer position(int n){if(n<0||n>lim)throw new IllegalArgumentException();pos=n;return this;}
 public IntBuffer limit(int n){if(n<0||n>cap)throw new IllegalArgumentException();lim=n;if(pos>n)pos=n;return this;}
 public IntBuffer duplicate(){IntBuffer b=new IntBuffer(data,base,cap);b.pos=pos;b.lim=lim;b.little=little;return b;}
 public IntBuffer asReadOnlyBuffer(){return duplicate();}
 public int get(int i){return read32(at(i));}public int get(){return get(pos++);}
 public IntBuffer get(int[] a){return get(a,0,a.length);}public IntBuffer get(int[] a,int off,int n){for(int i=0;i<n;i++)a[off+i]=get();return this;}
 public IntBuffer put(int i,int v){write32(at(i),v);return this;}public IntBuffer put(int v){return put(pos++,v);}
 public IntBuffer put(int[] a){return put(a,0,a.length);}public IntBuffer put(int[] a,int off,int n){for(int i=0;i<n;i++)put(a[off+i]);return this;}
 public IntBuffer put(IntBuffer b){if(b==this)throw new IllegalArgumentException();while(b.hasRemaining())put(b.get());return this;}
}
