package pm.micro3d;
public final class Log {
 public static int e(String tag,String msg){System.err.println(tag+": "+msg);return 0;}
 public static int e(String tag,String msg,Throwable t){e(tag,msg);t.printStackTrace();return 0;}
 public static int w(String tag,String msg){return e(tag,msg);}
 public static int d(String tag,String msg){return 0;}
}
