package pm.micro3d;
public class Buffer {
 public final byte[] data;protected int pos,lim,cap;public final int elementSize; protected final int base; protected boolean little=true;
 Buffer(byte[] a,int b,int c,int size){data=a;base=b;cap=lim=c;elementSize=size;}
 public int position(){return pos;}public int capacity(){return cap;}public int remaining(){return lim-pos;}public boolean hasRemaining(){return pos<lim;}public int limit(){return lim;}
 public int byteOffset(){return base+pos*elementSize;}
 protected int at(int i){if(i<0||i>=lim)throw new IndexOutOfBoundsException();return base+i*elementSize;}
 public int read32(int off){return little? (data[off]&255)|((data[off+1]&255)<<8)|((data[off+2]&255)<<16)|(data[off+3]<<24) : (data[off]<<24)|((data[off+1]&255)<<16)|((data[off+2]&255)<<8)|(data[off+3]&255);}
 public void write32(int off,int value){if(little){for(int i=0;i<4;i++)data[off+i]=(byte)(value>>>(i*8));}else for(int i=0;i<4;i++)data[off+i]=(byte)(value>>>((3-i)*8));}
}
