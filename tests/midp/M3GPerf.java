import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
import javax.microedition.m3g.*;
/** Fixed work, no frame limiter; run unchanged on baseline and optimized VM. */
public class M3GPerf extends MIDlet implements Runnable {
 public void startApp(){new Thread(this).start();}
 public void pauseApp(){} public void destroyApp(boolean unconditional){}
 public void run(){try{
  Transform t=new Transform();long begin=System.currentTimeMillis();
  for(int i=0;i<3000;i++){t.postTranslate(0.01f,0,0);t.postRotate(1,0,0,1);}
  float[] matrix=new float[16];t.get(matrix);
  System.out.println("M3G_BENCH transforms=6000 ms="+(System.currentTimeMillis()-begin));
  VertexArray va=new VertexArray(3,3,2);va.set(0,3,new short[]{-1,-1,0,1,-1,0,0,1,0});
  VertexBuffer vb=new VertexBuffer();vb.setPositions(va,1,null);vb.setDefaultColor(0xffff0000);
  PolygonMode pm=new PolygonMode();pm.setCulling(PolygonMode.CULL_NONE);Appearance ap=new Appearance();ap.setPolygonMode(pm);
  Mesh mesh=new Mesh(vb,new TriangleStripArray(0,new int[]{3}),ap);mesh.setTranslation(0,0,-3);
  World world=new World();world.addChild(mesh);Camera cam=new Camera();cam.setPerspective(60,0.75f,0.1f,100);world.addChild(cam);world.setActiveCamera(cam);
  Background bg=new Background();bg.setColor(0xff103050);world.setBackground(bg);
  Image image=Image.createImage(240,320);Graphics g=image.getGraphics();Graphics3D renderer=Graphics3D.getInstance();
  for(int i=0;i<10;i++){renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();}
  begin=System.currentTimeMillis();
  for(int i=0;i<180;i++){
   g.setColor(0x00ff00);g.fillRect(0,0,240,320);
   renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();
   g.setColor(0xffffff);g.fillRect(0,0,4,4);
  }
  long elapsed=System.currentTimeMillis()-begin;
  int[] pixels=new int[240*320];image.getRGB(pixels,0,240,0,0,240,320);
  if((pixels[160*240+120]&0xffffff)!=0xff0000 || (pixels[0]&0xffffff)!=0xffffff)throw new RuntimeException("mixed render corruption");
  System.out.println("M3G_BENCH frames=180 ms="+elapsed+" fps_x100="+(18000000/elapsed));
  System.out.println("M3G_BENCH_OK");
 }catch(Throwable e){System.out.println("M3G_BENCH_FAILED "+e);e.printStackTrace();}finally{notifyDestroyed();}}
}
