package pm.micro3d;
public final class SparseIntArray {
 private int[] keys=new int[8],values=new int[8];private int size;
 public SparseIntArray(){} public SparseIntArray(int capacity){if(capacity>8){keys=new int[capacity];values=new int[capacity];}}
 public int size(){return size;}public int keyAt(int i){return keys[i];}public int valueAt(int i){return values[i];}
 public int get(int key){return get(key,0);}public int get(int key,int def){int i=indexOfKey(key);return i<0?def:values[i];}
 public int indexOfKey(int key){for(int i=0;i<size;i++){if(keys[i]==key)return i;if(keys[i]>key)return ~i;}return ~size;}
 public void put(int key,int value){int i=indexOfKey(key);if(i>=0){values[i]=value;return;}i=~i;if(size==keys.length){int[] k=new int[size*2],v=new int[size*2];System.arraycopy(keys,0,k,0,size);System.arraycopy(values,0,v,0,size);keys=k;values=v;}System.arraycopy(keys,i,keys,i+1,size-i);System.arraycopy(values,i,values,i+1,size-i);keys[i]=key;values[i]=value;size++;}
 public void append(int key,int value){put(key,value);}
}
