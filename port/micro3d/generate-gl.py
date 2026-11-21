#!/usr/bin/env python3
from pathlib import Path
import re,os
root=Path(__file__).resolve().parents[2]
out=root/'phoneME/midp/src/micro3d/classes/pm/micro3d/GLES20.java'
# Scalar calls are generated with the same operation table on both architectures.
methods=[('glActiveTexture','i'),('glAttachShader','ii'),('glBindBuffer','ii'),('glBindTexture','ii'),('glBlendColor','ffff'),('glBlendEquation','i'),('glBlendFunc','ii'),('glBlendFuncSeparate','iiii'),('glClear','i'),('glClearColor','ffff'),('glCompileShader','i'),('glCreateProgram',''),('glCreateShader','i'),('glDeleteProgram','i'),('glDeleteShader','i'),('glDepthFunc','i'),('glDepthMask','b'),('glDisable','i'),('glDisableVertexAttribArray','i'),('glDrawArrays','iii'),('glEnable','i'),('glEnableVertexAttribArray','i'),('glFlush',''),('glGetError',''),('glIsTexture','i'),('glLinkProgram','i'),('glReleaseShaderCompiler',''),('glScissor','iiii'),('glTexParameteri','iii'),('glUniform1f','if'),('glUniform1i','ii'),('glUniform2f','iff'),('glUniform3f','ifff'),('glUseProgram','i'),('glVertexAttrib2f','iff'),('glVertexAttrib3f','ifff'),('glViewport','iiii')]
returns={'glCreateProgram':'int','glCreateShader':'int','glGetError':'int','glIsTexture':'boolean'}
java=['package pm.micro3d; public final class GLES20 {']
header_path=Path(os.environ.get('SDL2_INCLUDE','/mnt/d/baiduyun/home/arm11.2/aarch64-none-linux-gnu/include/SDL2')).parent/'GLES2/gl2.h'
header=header_path.read_text() if header_path.exists() else re.sub(r'public static final int (GL_\w+)=(0x[0-9a-fA-F]+|\d+);',r'#define \1 \2',out.read_text())
for name,val in re.findall(r'#define\s+(GL_\w+)\s+(0x[0-9a-fA-F]+|\d+)\b',header):
 if int(val,0)<=0x7fffffff:java+=[f'public static final int {name}={val};']
java+=['''public static native int call0(int op,int[] args,byte[] d0,byte[] d1,byte[] d2,byte[] d3,byte[] d4,byte[] d5);
 public static int call(int op,int[] args,byte[] d0,byte[] d1,byte[] d2,byte[] d3,byte[] d4,byte[] d5){return call0(op,args,d0,d1,d2,d3,d4,d5);}
 static int rpc(int op,int[] a){return call(op,a,null,null,null,null,null,null);}
 public static native boolean image0(int op,int[] dimensions,int[] pixels,int[] baseline);
 public static boolean uploadPixels(int[] pixels,int[] baseline,int w,int h,boolean overlay){return image0(overlay?1:0,new int[]{w,h},pixels,baseline);}
 private static int[] pixelBuffer;
 public static int[] pixels(int w,int h){if(pixelBuffer==null || pixelBuffer.length!=w*h)pixelBuffer=new int[w*h];image0(2,new int[]{w,h},pixelBuffer,null);return pixelBuffer;}
 public static void context(int w,int h){rpc(100,new int[]{w,h});}
 public static native void packInts0(int[] values,int offset,int count,byte[] out);
 public static native void packFloats0(float[] values,int offset,int count,byte[] out);
 public static byte[] ints(int[] values){byte[] bytes=new byte[values.length*4];packInts0(values,0,values.length,bytes);return bytes;}
 public static byte[] floats(float[] values,int offset,int n){byte[] bytes=new byte[n*4];packFloats0(values,offset,n,bytes);return bytes;}
 static byte[] string(String s){try{return (s+"\\0").getBytes("UTF-8");}catch(Exception e){throw new RuntimeException(e.toString());}}
 static int f(float v){return Float.floatToIntBits(v);}
''']
server=[]
for opcode,(name,types) in enumerate(methods,1):
 ret=returns.get(name,'void');params=[];packed=[];native=[]
 for i,t in enumerate(types):
  ty={'i':'int','f':'float','b':'boolean'}[t];params+=[f'{ty} a{i}'];packed+=[f'f(a{i})' if t=='f' else f'(a{i}?1:0)' if t=='b' else f'a{i}'];native+=[f'F({i})' if t=='f' else f'I({i})']
 expr=f'rpc({opcode},new int[]{{'+','.join(packed)+'})'
 java+=['public static '+ret+' '+name+'('+','.join(params)+'){'+('return '+expr+('!=0' if ret=='boolean' else '')+';' if ret!='void' else expr+';')+'}']
 server+=[f'case {opcode}: '+('result=' if ret!='void' else '')+name+'('+','.join(native)+');break;']
java+=['''
 public static void deleteTexture(int id){rpc(117,new int[]{id});}
 public static void glGenTextures(int n,IntBuffer out){call(101,new int[]{n,out.byteOffset()},out.data,null,null,null,null,null);}
 public static void glGenBuffers(int n,IntBuffer out){call(102,new int[]{n,out.byteOffset()},out.data,null,null,null,null,null);}
 public static void glShaderSource(int id,String src){call(103,new int[]{id},string(src),null,null,null,null,null);}
 public static int glGetAttribLocation(int id,String name){return call(104,new int[]{id},string(name),null,null,null,null,null);}
 public static int glGetUniformLocation(int id,String name){return call(105,new int[]{id},string(name),null,null,null,null,null);}
 public static void glGetProgramiv(int id,int flag,int[] out,int offset){byte[] b=new byte[4];call(106,new int[]{id,flag},b,null,null,null,null,null);out[offset]=ByteBuffer.wrap(b).asIntBuffer().get(0);}
 public static void glGetShaderiv(int id,int flag,int[] out,int offset){byte[] b=new byte[4];call(107,new int[]{id,flag},b,null,null,null,null,null);out[offset]=ByteBuffer.wrap(b).asIntBuffer().get(0);}
 static String log(int op,int id){byte[] b=new byte[4096];call(op,new int[]{id},b,null,null,null,null,null);int n=0;while(n<b.length&&b[n]!=0)n++;return new String(b,0,n);}
 public static String glGetProgramInfoLog(int id){return log(108,id);}
 public static String glGetShaderInfoLog(int id){return log(109,id);}
 public static void glUniformMatrix4fv(int id,int n,boolean trans,float[] a,int off){call(110,new int[]{id,n,trans?1:0},floats(a,off,n*16),null,null,null,null,null);}
 public static void glUniformMatrix3fv(int id,int n,boolean trans,float[] a,int off){call(111,new int[]{id,n,trans?1:0},floats(a,off,n*9),null,null,null,null,null);}
 public static void glBufferData(int target,int size,Buffer b,int usage){call(112,new int[]{target,size,usage,b==null?0:b.byteOffset()},b==null?null:b.data,null,null,null,null,null);}
 public static void glTexImage2D(int target,int level,int internal,int w,int h,int border,int format,int type,Buffer b){call(113,new int[]{target,level,internal,w,h,border,format,type,b==null?0:b.byteOffset()},b==null?null:b.data,null,null,null,null,null);}
 public static void glReadPixels(int x,int y,int w,int h,int format,int type,Buffer b){call(114,new int[]{x,y,w,h,format,type,b.byteOffset()},b.data,null,null,null,null,null);}
 public static void glVertexAttribPointer(int id,int size,int type,boolean normal,int stride,int off){rpc(115,new int[]{id,size,type,normal?1:0,stride,off});}
 public static void glVertexAttribPointer(int id,int size,int type,boolean normal,int stride,Buffer b){call(116,new int[]{id,size,type,normal?1:0,stride,b.byteOffset()},b.data,null,null,null,null,null);}
}
''']
def update(p,s):
 if not p.exists() or p.read_text()!=s:p.write_text(s)
update(out,'\n'.join(java))
update(root/'port/micro3d/generated-gl.inc','\n'.join(server)+'\n')
