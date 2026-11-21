package pm.micro3d; public final class GLES20 {
public static final int GL_GLES_PROTOTYPES=1;
public static final int GL_ES_VERSION_2_0=1;
public static final int GL_DEPTH_BUFFER_BIT=0x00000100;
public static final int GL_STENCIL_BUFFER_BIT=0x00000400;
public static final int GL_COLOR_BUFFER_BIT=0x00004000;
public static final int GL_FALSE=0;
public static final int GL_TRUE=1;
public static final int GL_POINTS=0x0000;
public static final int GL_LINES=0x0001;
public static final int GL_LINE_LOOP=0x0002;
public static final int GL_LINE_STRIP=0x0003;
public static final int GL_TRIANGLES=0x0004;
public static final int GL_TRIANGLE_STRIP=0x0005;
public static final int GL_TRIANGLE_FAN=0x0006;
public static final int GL_ZERO=0;
public static final int GL_ONE=1;
public static final int GL_SRC_COLOR=0x0300;
public static final int GL_ONE_MINUS_SRC_COLOR=0x0301;
public static final int GL_SRC_ALPHA=0x0302;
public static final int GL_ONE_MINUS_SRC_ALPHA=0x0303;
public static final int GL_DST_ALPHA=0x0304;
public static final int GL_ONE_MINUS_DST_ALPHA=0x0305;
public static final int GL_DST_COLOR=0x0306;
public static final int GL_ONE_MINUS_DST_COLOR=0x0307;
public static final int GL_SRC_ALPHA_SATURATE=0x0308;
public static final int GL_FUNC_ADD=0x8006;
public static final int GL_BLEND_EQUATION=0x8009;
public static final int GL_BLEND_EQUATION_RGB=0x8009;
public static final int GL_BLEND_EQUATION_ALPHA=0x883D;
public static final int GL_FUNC_SUBTRACT=0x800A;
public static final int GL_FUNC_REVERSE_SUBTRACT=0x800B;
public static final int GL_BLEND_DST_RGB=0x80C8;
public static final int GL_BLEND_SRC_RGB=0x80C9;
public static final int GL_BLEND_DST_ALPHA=0x80CA;
public static final int GL_BLEND_SRC_ALPHA=0x80CB;
public static final int GL_CONSTANT_COLOR=0x8001;
public static final int GL_ONE_MINUS_CONSTANT_COLOR=0x8002;
public static final int GL_CONSTANT_ALPHA=0x8003;
public static final int GL_ONE_MINUS_CONSTANT_ALPHA=0x8004;
public static final int GL_BLEND_COLOR=0x8005;
public static final int GL_ARRAY_BUFFER=0x8892;
public static final int GL_ELEMENT_ARRAY_BUFFER=0x8893;
public static final int GL_ARRAY_BUFFER_BINDING=0x8894;
public static final int GL_ELEMENT_ARRAY_BUFFER_BINDING=0x8895;
public static final int GL_STREAM_DRAW=0x88E0;
public static final int GL_STATIC_DRAW=0x88E4;
public static final int GL_DYNAMIC_DRAW=0x88E8;
public static final int GL_BUFFER_SIZE=0x8764;
public static final int GL_BUFFER_USAGE=0x8765;
public static final int GL_CURRENT_VERTEX_ATTRIB=0x8626;
public static final int GL_FRONT=0x0404;
public static final int GL_BACK=0x0405;
public static final int GL_FRONT_AND_BACK=0x0408;
public static final int GL_TEXTURE_2D=0x0DE1;
public static final int GL_CULL_FACE=0x0B44;
public static final int GL_BLEND=0x0BE2;
public static final int GL_DITHER=0x0BD0;
public static final int GL_STENCIL_TEST=0x0B90;
public static final int GL_DEPTH_TEST=0x0B71;
public static final int GL_SCISSOR_TEST=0x0C11;
public static final int GL_POLYGON_OFFSET_FILL=0x8037;
public static final int GL_SAMPLE_ALPHA_TO_COVERAGE=0x809E;
public static final int GL_SAMPLE_COVERAGE=0x80A0;
public static final int GL_NO_ERROR=0;
public static final int GL_INVALID_ENUM=0x0500;
public static final int GL_INVALID_VALUE=0x0501;
public static final int GL_INVALID_OPERATION=0x0502;
public static final int GL_OUT_OF_MEMORY=0x0505;
public static final int GL_CW=0x0900;
public static final int GL_CCW=0x0901;
public static final int GL_LINE_WIDTH=0x0B21;
public static final int GL_ALIASED_POINT_SIZE_RANGE=0x846D;
public static final int GL_ALIASED_LINE_WIDTH_RANGE=0x846E;
public static final int GL_CULL_FACE_MODE=0x0B45;
public static final int GL_FRONT_FACE=0x0B46;
public static final int GL_DEPTH_RANGE=0x0B70;
public static final int GL_DEPTH_WRITEMASK=0x0B72;
public static final int GL_DEPTH_CLEAR_VALUE=0x0B73;
public static final int GL_DEPTH_FUNC=0x0B74;
public static final int GL_STENCIL_CLEAR_VALUE=0x0B91;
public static final int GL_STENCIL_FUNC=0x0B92;
public static final int GL_STENCIL_FAIL=0x0B94;
public static final int GL_STENCIL_PASS_DEPTH_FAIL=0x0B95;
public static final int GL_STENCIL_PASS_DEPTH_PASS=0x0B96;
public static final int GL_STENCIL_REF=0x0B97;
public static final int GL_STENCIL_VALUE_MASK=0x0B93;
public static final int GL_STENCIL_WRITEMASK=0x0B98;
public static final int GL_STENCIL_BACK_FUNC=0x8800;
public static final int GL_STENCIL_BACK_FAIL=0x8801;
public static final int GL_STENCIL_BACK_PASS_DEPTH_FAIL=0x8802;
public static final int GL_STENCIL_BACK_PASS_DEPTH_PASS=0x8803;
public static final int GL_STENCIL_BACK_REF=0x8CA3;
public static final int GL_STENCIL_BACK_VALUE_MASK=0x8CA4;
public static final int GL_STENCIL_BACK_WRITEMASK=0x8CA5;
public static final int GL_VIEWPORT=0x0BA2;
public static final int GL_SCISSOR_BOX=0x0C10;
public static final int GL_COLOR_CLEAR_VALUE=0x0C22;
public static final int GL_COLOR_WRITEMASK=0x0C23;
public static final int GL_UNPACK_ALIGNMENT=0x0CF5;
public static final int GL_PACK_ALIGNMENT=0x0D05;
public static final int GL_MAX_TEXTURE_SIZE=0x0D33;
public static final int GL_MAX_VIEWPORT_DIMS=0x0D3A;
public static final int GL_SUBPIXEL_BITS=0x0D50;
public static final int GL_RED_BITS=0x0D52;
public static final int GL_GREEN_BITS=0x0D53;
public static final int GL_BLUE_BITS=0x0D54;
public static final int GL_ALPHA_BITS=0x0D55;
public static final int GL_DEPTH_BITS=0x0D56;
public static final int GL_STENCIL_BITS=0x0D57;
public static final int GL_POLYGON_OFFSET_UNITS=0x2A00;
public static final int GL_POLYGON_OFFSET_FACTOR=0x8038;
public static final int GL_TEXTURE_BINDING_2D=0x8069;
public static final int GL_SAMPLE_BUFFERS=0x80A8;
public static final int GL_SAMPLES=0x80A9;
public static final int GL_SAMPLE_COVERAGE_VALUE=0x80AA;
public static final int GL_SAMPLE_COVERAGE_INVERT=0x80AB;
public static final int GL_NUM_COMPRESSED_TEXTURE_FORMATS=0x86A2;
public static final int GL_COMPRESSED_TEXTURE_FORMATS=0x86A3;
public static final int GL_DONT_CARE=0x1100;
public static final int GL_FASTEST=0x1101;
public static final int GL_NICEST=0x1102;
public static final int GL_GENERATE_MIPMAP_HINT=0x8192;
public static final int GL_BYTE=0x1400;
public static final int GL_UNSIGNED_BYTE=0x1401;
public static final int GL_SHORT=0x1402;
public static final int GL_UNSIGNED_SHORT=0x1403;
public static final int GL_INT=0x1404;
public static final int GL_UNSIGNED_INT=0x1405;
public static final int GL_FLOAT=0x1406;
public static final int GL_FIXED=0x140C;
public static final int GL_DEPTH_COMPONENT=0x1902;
public static final int GL_ALPHA=0x1906;
public static final int GL_RGB=0x1907;
public static final int GL_RGBA=0x1908;
public static final int GL_LUMINANCE=0x1909;
public static final int GL_LUMINANCE_ALPHA=0x190A;
public static final int GL_UNSIGNED_SHORT_4_4_4_4=0x8033;
public static final int GL_UNSIGNED_SHORT_5_5_5_1=0x8034;
public static final int GL_UNSIGNED_SHORT_5_6_5=0x8363;
public static final int GL_FRAGMENT_SHADER=0x8B30;
public static final int GL_VERTEX_SHADER=0x8B31;
public static final int GL_MAX_VERTEX_ATTRIBS=0x8869;
public static final int GL_MAX_VERTEX_UNIFORM_VECTORS=0x8DFB;
public static final int GL_MAX_VARYING_VECTORS=0x8DFC;
public static final int GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS=0x8B4D;
public static final int GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS=0x8B4C;
public static final int GL_MAX_TEXTURE_IMAGE_UNITS=0x8872;
public static final int GL_MAX_FRAGMENT_UNIFORM_VECTORS=0x8DFD;
public static final int GL_SHADER_TYPE=0x8B4F;
public static final int GL_DELETE_STATUS=0x8B80;
public static final int GL_LINK_STATUS=0x8B82;
public static final int GL_VALIDATE_STATUS=0x8B83;
public static final int GL_ATTACHED_SHADERS=0x8B85;
public static final int GL_ACTIVE_UNIFORMS=0x8B86;
public static final int GL_ACTIVE_UNIFORM_MAX_LENGTH=0x8B87;
public static final int GL_ACTIVE_ATTRIBUTES=0x8B89;
public static final int GL_ACTIVE_ATTRIBUTE_MAX_LENGTH=0x8B8A;
public static final int GL_SHADING_LANGUAGE_VERSION=0x8B8C;
public static final int GL_CURRENT_PROGRAM=0x8B8D;
public static final int GL_NEVER=0x0200;
public static final int GL_LESS=0x0201;
public static final int GL_EQUAL=0x0202;
public static final int GL_LEQUAL=0x0203;
public static final int GL_GREATER=0x0204;
public static final int GL_NOTEQUAL=0x0205;
public static final int GL_GEQUAL=0x0206;
public static final int GL_ALWAYS=0x0207;
public static final int GL_KEEP=0x1E00;
public static final int GL_REPLACE=0x1E01;
public static final int GL_INCR=0x1E02;
public static final int GL_DECR=0x1E03;
public static final int GL_INVERT=0x150A;
public static final int GL_INCR_WRAP=0x8507;
public static final int GL_DECR_WRAP=0x8508;
public static final int GL_VENDOR=0x1F00;
public static final int GL_RENDERER=0x1F01;
public static final int GL_VERSION=0x1F02;
public static final int GL_EXTENSIONS=0x1F03;
public static final int GL_NEAREST=0x2600;
public static final int GL_LINEAR=0x2601;
public static final int GL_NEAREST_MIPMAP_NEAREST=0x2700;
public static final int GL_LINEAR_MIPMAP_NEAREST=0x2701;
public static final int GL_NEAREST_MIPMAP_LINEAR=0x2702;
public static final int GL_LINEAR_MIPMAP_LINEAR=0x2703;
public static final int GL_TEXTURE_MAG_FILTER=0x2800;
public static final int GL_TEXTURE_MIN_FILTER=0x2801;
public static final int GL_TEXTURE_WRAP_S=0x2802;
public static final int GL_TEXTURE_WRAP_T=0x2803;
public static final int GL_TEXTURE=0x1702;
public static final int GL_TEXTURE_CUBE_MAP=0x8513;
public static final int GL_TEXTURE_BINDING_CUBE_MAP=0x8514;
public static final int GL_TEXTURE_CUBE_MAP_POSITIVE_X=0x8515;
public static final int GL_TEXTURE_CUBE_MAP_NEGATIVE_X=0x8516;
public static final int GL_TEXTURE_CUBE_MAP_POSITIVE_Y=0x8517;
public static final int GL_TEXTURE_CUBE_MAP_NEGATIVE_Y=0x8518;
public static final int GL_TEXTURE_CUBE_MAP_POSITIVE_Z=0x8519;
public static final int GL_TEXTURE_CUBE_MAP_NEGATIVE_Z=0x851A;
public static final int GL_MAX_CUBE_MAP_TEXTURE_SIZE=0x851C;
public static final int GL_TEXTURE0=0x84C0;
public static final int GL_TEXTURE1=0x84C1;
public static final int GL_TEXTURE2=0x84C2;
public static final int GL_TEXTURE3=0x84C3;
public static final int GL_TEXTURE4=0x84C4;
public static final int GL_TEXTURE5=0x84C5;
public static final int GL_TEXTURE6=0x84C6;
public static final int GL_TEXTURE7=0x84C7;
public static final int GL_TEXTURE8=0x84C8;
public static final int GL_TEXTURE9=0x84C9;
public static final int GL_TEXTURE10=0x84CA;
public static final int GL_TEXTURE11=0x84CB;
public static final int GL_TEXTURE12=0x84CC;
public static final int GL_TEXTURE13=0x84CD;
public static final int GL_TEXTURE14=0x84CE;
public static final int GL_TEXTURE15=0x84CF;
public static final int GL_TEXTURE16=0x84D0;
public static final int GL_TEXTURE17=0x84D1;
public static final int GL_TEXTURE18=0x84D2;
public static final int GL_TEXTURE19=0x84D3;
public static final int GL_TEXTURE20=0x84D4;
public static final int GL_TEXTURE21=0x84D5;
public static final int GL_TEXTURE22=0x84D6;
public static final int GL_TEXTURE23=0x84D7;
public static final int GL_TEXTURE24=0x84D8;
public static final int GL_TEXTURE25=0x84D9;
public static final int GL_TEXTURE26=0x84DA;
public static final int GL_TEXTURE27=0x84DB;
public static final int GL_TEXTURE28=0x84DC;
public static final int GL_TEXTURE29=0x84DD;
public static final int GL_TEXTURE30=0x84DE;
public static final int GL_TEXTURE31=0x84DF;
public static final int GL_ACTIVE_TEXTURE=0x84E0;
public static final int GL_REPEAT=0x2901;
public static final int GL_CLAMP_TO_EDGE=0x812F;
public static final int GL_MIRRORED_REPEAT=0x8370;
public static final int GL_FLOAT_VEC2=0x8B50;
public static final int GL_FLOAT_VEC3=0x8B51;
public static final int GL_FLOAT_VEC4=0x8B52;
public static final int GL_INT_VEC2=0x8B53;
public static final int GL_INT_VEC3=0x8B54;
public static final int GL_INT_VEC4=0x8B55;
public static final int GL_BOOL=0x8B56;
public static final int GL_BOOL_VEC2=0x8B57;
public static final int GL_BOOL_VEC3=0x8B58;
public static final int GL_BOOL_VEC4=0x8B59;
public static final int GL_FLOAT_MAT2=0x8B5A;
public static final int GL_FLOAT_MAT3=0x8B5B;
public static final int GL_FLOAT_MAT4=0x8B5C;
public static final int GL_SAMPLER_2D=0x8B5E;
public static final int GL_SAMPLER_CUBE=0x8B60;
public static final int GL_VERTEX_ATTRIB_ARRAY_ENABLED=0x8622;
public static final int GL_VERTEX_ATTRIB_ARRAY_SIZE=0x8623;
public static final int GL_VERTEX_ATTRIB_ARRAY_STRIDE=0x8624;
public static final int GL_VERTEX_ATTRIB_ARRAY_TYPE=0x8625;
public static final int GL_VERTEX_ATTRIB_ARRAY_NORMALIZED=0x886A;
public static final int GL_VERTEX_ATTRIB_ARRAY_POINTER=0x8645;
public static final int GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING=0x889F;
public static final int GL_IMPLEMENTATION_COLOR_READ_TYPE=0x8B9A;
public static final int GL_IMPLEMENTATION_COLOR_READ_FORMAT=0x8B9B;
public static final int GL_COMPILE_STATUS=0x8B81;
public static final int GL_INFO_LOG_LENGTH=0x8B84;
public static final int GL_SHADER_SOURCE_LENGTH=0x8B88;
public static final int GL_SHADER_COMPILER=0x8DFA;
public static final int GL_SHADER_BINARY_FORMATS=0x8DF8;
public static final int GL_NUM_SHADER_BINARY_FORMATS=0x8DF9;
public static final int GL_LOW_FLOAT=0x8DF0;
public static final int GL_MEDIUM_FLOAT=0x8DF1;
public static final int GL_HIGH_FLOAT=0x8DF2;
public static final int GL_LOW_INT=0x8DF3;
public static final int GL_MEDIUM_INT=0x8DF4;
public static final int GL_HIGH_INT=0x8DF5;
public static final int GL_FRAMEBUFFER=0x8D40;
public static final int GL_RENDERBUFFER=0x8D41;
public static final int GL_RGBA4=0x8056;
public static final int GL_RGB5_A1=0x8057;
public static final int GL_RGB565=0x8D62;
public static final int GL_DEPTH_COMPONENT16=0x81A5;
public static final int GL_STENCIL_INDEX8=0x8D48;
public static final int GL_RENDERBUFFER_WIDTH=0x8D42;
public static final int GL_RENDERBUFFER_HEIGHT=0x8D43;
public static final int GL_RENDERBUFFER_INTERNAL_FORMAT=0x8D44;
public static final int GL_RENDERBUFFER_RED_SIZE=0x8D50;
public static final int GL_RENDERBUFFER_GREEN_SIZE=0x8D51;
public static final int GL_RENDERBUFFER_BLUE_SIZE=0x8D52;
public static final int GL_RENDERBUFFER_ALPHA_SIZE=0x8D53;
public static final int GL_RENDERBUFFER_DEPTH_SIZE=0x8D54;
public static final int GL_RENDERBUFFER_STENCIL_SIZE=0x8D55;
public static final int GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE=0x8CD0;
public static final int GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME=0x8CD1;
public static final int GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL=0x8CD2;
public static final int GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE=0x8CD3;
public static final int GL_COLOR_ATTACHMENT0=0x8CE0;
public static final int GL_DEPTH_ATTACHMENT=0x8D00;
public static final int GL_STENCIL_ATTACHMENT=0x8D20;
public static final int GL_NONE=0;
public static final int GL_FRAMEBUFFER_COMPLETE=0x8CD5;
public static final int GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT=0x8CD6;
public static final int GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT=0x8CD7;
public static final int GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS=0x8CD9;
public static final int GL_FRAMEBUFFER_UNSUPPORTED=0x8CDD;
public static final int GL_FRAMEBUFFER_BINDING=0x8CA6;
public static final int GL_RENDERBUFFER_BINDING=0x8CA7;
public static final int GL_MAX_RENDERBUFFER_SIZE=0x84E8;
public static final int GL_INVALID_FRAMEBUFFER_OPERATION=0x0506;
public static native int call0(int op,int[] args,byte[] d0,byte[] d1,byte[] d2,byte[] d3,byte[] d4,byte[] d5);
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
 static byte[] string(String s){try{return (s+"\0").getBytes("UTF-8");}catch(Exception e){throw new RuntimeException(e.toString());}}
 static int f(float v){return Float.floatToIntBits(v);}

public static void glActiveTexture(int a0){rpc(1,new int[]{a0});}
public static void glAttachShader(int a0,int a1){rpc(2,new int[]{a0,a1});}
public static void glBindBuffer(int a0,int a1){rpc(3,new int[]{a0,a1});}
public static void glBindTexture(int a0,int a1){rpc(4,new int[]{a0,a1});}
public static void glBlendColor(float a0,float a1,float a2,float a3){rpc(5,new int[]{f(a0),f(a1),f(a2),f(a3)});}
public static void glBlendEquation(int a0){rpc(6,new int[]{a0});}
public static void glBlendFunc(int a0,int a1){rpc(7,new int[]{a0,a1});}
public static void glBlendFuncSeparate(int a0,int a1,int a2,int a3){rpc(8,new int[]{a0,a1,a2,a3});}
public static void glClear(int a0){rpc(9,new int[]{a0});}
public static void glClearColor(float a0,float a1,float a2,float a3){rpc(10,new int[]{f(a0),f(a1),f(a2),f(a3)});}
public static void glCompileShader(int a0){rpc(11,new int[]{a0});}
public static int glCreateProgram(){return rpc(12,new int[]{});}
public static int glCreateShader(int a0){return rpc(13,new int[]{a0});}
public static void glDeleteProgram(int a0){rpc(14,new int[]{a0});}
public static void glDeleteShader(int a0){rpc(15,new int[]{a0});}
public static void glDepthFunc(int a0){rpc(16,new int[]{a0});}
public static void glDepthMask(boolean a0){rpc(17,new int[]{(a0?1:0)});}
public static void glDisable(int a0){rpc(18,new int[]{a0});}
public static void glDisableVertexAttribArray(int a0){rpc(19,new int[]{a0});}
public static void glDrawArrays(int a0,int a1,int a2){rpc(20,new int[]{a0,a1,a2});}
public static void glEnable(int a0){rpc(21,new int[]{a0});}
public static void glEnableVertexAttribArray(int a0){rpc(22,new int[]{a0});}
public static void glFlush(){rpc(23,new int[]{});}
public static int glGetError(){return rpc(24,new int[]{});}
public static boolean glIsTexture(int a0){return rpc(25,new int[]{a0})!=0;}
public static void glLinkProgram(int a0){rpc(26,new int[]{a0});}
public static void glReleaseShaderCompiler(){rpc(27,new int[]{});}
public static void glScissor(int a0,int a1,int a2,int a3){rpc(28,new int[]{a0,a1,a2,a3});}
public static void glTexParameteri(int a0,int a1,int a2){rpc(29,new int[]{a0,a1,a2});}
public static void glUniform1f(int a0,float a1){rpc(30,new int[]{a0,f(a1)});}
public static void glUniform1i(int a0,int a1){rpc(31,new int[]{a0,a1});}
public static void glUniform2f(int a0,float a1,float a2){rpc(32,new int[]{a0,f(a1),f(a2)});}
public static void glUniform3f(int a0,float a1,float a2,float a3){rpc(33,new int[]{a0,f(a1),f(a2),f(a3)});}
public static void glUseProgram(int a0){rpc(34,new int[]{a0});}
public static void glVertexAttrib2f(int a0,float a1,float a2){rpc(35,new int[]{a0,f(a1),f(a2)});}
public static void glVertexAttrib3f(int a0,float a1,float a2,float a3){rpc(36,new int[]{a0,f(a1),f(a2),f(a3)});}
public static void glViewport(int a0,int a1,int a2,int a3){rpc(37,new int[]{a0,a1,a2,a3});}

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
