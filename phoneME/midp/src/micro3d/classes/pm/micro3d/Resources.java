package pm.micro3d;
import java.io.*;
public final class Resources {
 public static byte[] bytes(String name) throws IOException {
  if(name==null)throw new NullPointerException();
  InputStream in=Resources.class.getResourceAsStream(name.charAt(0)=='/'?name:"/"+name);if(in==null)throw new IOException(name);
  ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] buf=new byte[4096];try{int n;while((n=in.read(buf))!=-1)out.write(buf,0,n);}finally{in.close();}return out.toByteArray();
 }
 public static boolean flag(String name){return "true".equals(System.getProperty(name));}
 public static long round(double a){return (long)Math.floor(a+0.5);}
 public static int leadingZeros(int v){if(v==0)return 32;int n=0;while(v>=0){n++;v<<=1;}return n;}
}
