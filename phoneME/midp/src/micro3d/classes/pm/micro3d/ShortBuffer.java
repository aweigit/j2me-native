package pm.micro3d;
public final class ShortBuffer extends Buffer {
 ShortBuffer(byte[] data,int base,int capacity){super(data,base,capacity,2);}
 public static ShortBuffer allocateDirect(int n){if(n<0)throw new IllegalArgumentException();return new ShortBuffer(new byte[n*2],0,n);}
 public static ShortBuffer allocate(int n){return allocateDirect(n);}
 public ShortBuffer rewind(){pos=0;return this;}public ShortBuffer clear(){pos=0;lim=cap;return this;}
 public ShortBuffer position(int n){if(n<0||n>lim)throw new IllegalArgumentException();pos=n;return this;}
 public ShortBuffer limit(int n){if(n<0||n>cap)throw new IllegalArgumentException();lim=n;if(pos>n)pos=n;return this;}
 public ShortBuffer duplicate(){ShortBuffer b=new ShortBuffer(data,base,cap);b.pos=pos;b.lim=lim;b.little=little;return b;}
 public ShortBuffer asReadOnlyBuffer(){return duplicate();}
 public short get(int i){return (short)((data[at(i)]&255)|(data[at(i)+1]<<8));}public short get(){return get(pos++);}
 public ShortBuffer get(short[] a){return get(a,0,a.length);}public ShortBuffer get(short[] a,int off,int n){for(int i=0;i<n;i++)a[off+i]=get();return this;}
 public ShortBuffer put(int i,short v){int p=at(i);data[p]=(byte)v;data[p+1]=(byte)(v>>8);return this;}public ShortBuffer put(short v){return put(pos++,v);}
 public ShortBuffer put(short[] a){return put(a,0,a.length);}public ShortBuffer put(short[] a,int off,int n){for(int i=0;i<n;i++)put(a[off+i]);return this;}
 public ShortBuffer put(ShortBuffer b){if(b==this)throw new IllegalArgumentException();while(b.hasRemaining())put(b.get());return this;}
}
