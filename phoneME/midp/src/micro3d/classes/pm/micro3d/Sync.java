package pm.micro3d;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;
import ru.woesss.j2me.micro3d.Render;
/** Synchronize completed GPU drawing before MIDP reads or modifies its target. */
public final class Sync {
 public static volatile Render active;
 public static void beforeDraw(Graphics g){Render r=active;if(r!=null&&r.gpuDirty&&r.isTarget(g))r.syncTo2D();}
 public static void beforeRead(Image image){Render r=active;if(r!=null&&r.gpuDirty&&r.isTargetImage(image))r.syncTo2D();}
}
