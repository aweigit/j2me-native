import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
import com.mascotcapsule.micro3d.v3.*;
public class Micro3DSmoke extends MIDlet {
 private Image result;
 static void check(boolean ok,String name){if(!ok)throw new RuntimeException(name);System.out.println("MICRO3D_OK "+name);}
 public void startApp(){try{test();Display.getDisplay(this).setCurrent(new Canvas(){protected void paint(Graphics g){g.drawImage(result,0,0,Graphics.TOP|Graphics.LEFT);g.setColor(0xffffff);g.drawString("MascotCapsule V3 PASS",4,160,Graphics.TOP|Graphics.LEFT);}});new Thread(){public void run(){try{Thread.sleep(3000);}catch(Exception ignored){}notifyDestroyed();}}.start();}catch(Throwable t){System.out.println("MICRO3D_SMOKE_FAIL "+t);t.printStackTrace();notifyDestroyed();}}
 void test() throws Exception{
  check(Util3D.sin(1024)==4096 && Util3D.cos(0)==4096,"fixed-point trigonometry");
  AffineTrans affine=new AffineTrans();affine.setIdentity();affine.m03=3;affine.m13=4;Vector3D point=affine.transPoint(new Vector3D(1,2,3));check(point.x==4&&point.y==6&&point.z==3,"affine point transform");
  Figure figure=new Figure("/triangle.mbac");ActionTable act=new ActionTable("/move.mtra");Texture texture=new Texture("/red.bmp",true);figure.setTexture(texture);
  check(figure.getNumPattern()==1&&figure.getNumTextures()==1,"MBAC model and BMP texture");check(act.getNumActions()==1&&act.getNumFrames(0)==(2<<16),"MTRA action metadata");
  FigureLayout layout=new FigureLayout();layout.setScale(4096,4096);layout.setCenter(64,64);Effect3D effect=new Effect3D();Graphics3D g3=new Graphics3D();
  result=Image.createImage(128,128);Graphics g=result.getGraphics();g.setColor(0x0000ff);g.fillRect(0,0,128,128);
  g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);g3.release(g);
  int[] pixels=new int[128*128];result.getRGB(pixels,0,128,0,0,128,128);System.out.println("MICRO3D_PIXELS center="+Integer.toHexString(pixels[64*128+64])+" corner="+Integer.toHexString(pixels[0]));
  check((pixels[64*128+64]&0xffffff)==0xff0000,"GLES2 textured figure");check((pixels[0]&0xffffff)==0x0000ff,"2D background preserved");
  figure.setPosture(act,0,0);g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.renderFigure(figure,0,0,layout,effect);g3.flush();g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+84]&0xffffff)==0xff0000,"action bone translation and queued draw");
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);g.setColor(0x00ff00);g.fillRect(80,60,8,8);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+84]&0xffffff)==0x00ff00,"2D overlay after 3D draw");
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);g.setColor(0x0000ff);g.fillRect(80,60,8,8);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+84]&0xffffff)==0x0000ff,"2D overlay matching original backdrop");
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);g.setColor(0x00ff00);g.fillRect(0,0,8,8);g3.drawFigure(figure,0,0,layout,effect);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[4*128+4]&0xffffff)==0x00ff00,"interleaved 3D-2D-3D");
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+84]&0xffffff)==0xff0000,"read pixels before release");g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.drawFigure(figure,0,0,layout,effect);g.copyArea(80,60,8,8,0,0,Graphics.TOP|Graphics.LEFT);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[4*128+4]&0xffffff)==0xff0000,"copyArea after pending GPU draw");
  int command=Graphics3D.PRIMITVE_TRIANGLES|Graphics3D.PDATA_COLOR_PER_COMMAND;
  int[] near={-40,-40,100,40,-40,100,0,40,100};int[] far={-40,-40,200,40,-40,200,0,40,200};
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.renderPrimitives(null,0,0,layout,effect,command,1,near,new int[0],new int[0],new int[]{0xff0000});g3.renderPrimitives(null,0,0,layout,effect,command,1,far,new int[0],new int[0],new int[]{0x00ff00});g3.flush();g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0xff0000,"primitive depth occlusion");
  int[] cmds={Graphics3D.COMMAND_LIST_VERSION_1_0,command|(1<<16),-40,-40,100,40,-40,100,0,40,100,0x00ff00,Graphics3D.COMMAND_FLUSH,Graphics3D.COMMAND_END};
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawCommandList((Texture)null,0,0,layout,effect,cmds);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0x00ff00,"command list triangle");
  Figure keyed=new Figure("/triangle-alpha.mbac");Texture transparent=new Texture("/transparent.bmp",true);keyed.setTexture(transparent);g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.drawFigure(keyed,0,0,layout,effect);g3.release(g);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0x0000ff,"BMP palette color key");
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g.setClip(56,56,16,16);g3.bind(g);g3.drawFigure(figure,0,0,layout,effect);g3.release(g);g.setClip(0,0,128,128);result.getRGB(pixels,0,128,0,0,128,128);check((pixels[30*128+74]&0xffffff)==0x0000ff,"Graphics clip retained");
  Figure retired=new Figure("/triangle.mbac");retired.setTexture(texture);
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);g3.bind(g);g3.renderFigure(retired,0,0,layout,effect);retired.dispose();g3.flush();g3.release(g);
  result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0x0000ff,"disposed queued figure skipped on exit");
  keyed.dispose();transparent.dispose();
  try{new Figure(new byte[]{1,2,3});throw new RuntimeException("bad model accepted");}catch(RuntimeException expected){check(expected.toString().indexOf("accepted")<0,"invalid model rejected");}
  figure.dispose();act.dispose();texture.dispose();g3.dispose();System.out.println("MICRO3D_SMOKE_OK");
 }
 public void pauseApp(){}public void destroyApp(boolean unconditional){}
}
