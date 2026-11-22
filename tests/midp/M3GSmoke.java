import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
import javax.microedition.m3g.*;
public class M3GSmoke extends MIDlet {
 public void startApp(){try{runTests();Display.getDisplay(this).setCurrent(new Canvas(){protected void paint(Graphics g){g.drawImage(result,0,0,Graphics.TOP|Graphics.LEFT);g.setColor(0xffffff);g.drawString("M3G GLES PASS",8,150,Graphics.TOP|Graphics.LEFT);}});new Thread(){public void run(){try{Thread.sleep(3000);}catch(Exception ignored){}notifyDestroyed();}}.start();}catch(Throwable t){System.out.println("M3G_SMOKE_FAIL "+t);t.printStackTrace();notifyDestroyed();}}
 static Image result;
 static void check(boolean ok,String what){if(!ok)throw new RuntimeException(what);System.out.println("M3G_OK "+what);}
 void runTests() throws Exception{
  Object3D[] loaded=Loader.load("/controller.m3g");
  check(loaded!=null && loaded.length==1 && loaded[0] instanceof AnimationController,"compressed M3G resource loader");
  AnimationController loadedControl=(AnimationController)loaded[0];
  check(loadedControl.getUserID()==12345 && loadedControl.getPosition(20)==27,"loaded object values");
  java.util.Hashtable params=(java.util.Hashtable)loadedControl.getUserObject();
  check(new String((byte[])params.get(new Integer(42))).equals("abc"),"loader user parameters");
  java.io.InputStream model=getClass().getResourceAsStream("/controller.m3g");byte[] blob=new byte[model.available()+5];int at=5,n;while((n=model.read(blob,at,blob.length-at))>0)at+=n;model.close();
  check(Loader.load(blob,5)[0] instanceof AnimationController,"M3G byte array offset loader");
  Transform t=new Transform();t.postTranslate(2,3,4);float[] p={1,1,1,1};t.transform(p);check(p[0]==3&&p[1]==4&&p[2]==5,"transform");t.invert();t.transform(p);check(Math.abs(p[0]-1)<0.001f,"inverse");
  AnimationController control=new AnimationController();control.setSpeed(2,10);control.setPosition(7,10);check(control.getPosition(20)==27,"float and long handles");
  KeyframeSequence sequence=new KeyframeSequence(2,3,KeyframeSequence.LINEAR);sequence.setKeyframe(0,0,new float[]{0,0,0});sequence.setKeyframe(1,1000,new float[]{10,0,0});sequence.setDuration(1000);AnimationTrack track=new AnimationTrack(sequence,AnimationTrack.TRANSLATION);AnimationController c=new AnimationController();c.setActiveInterval(0,1001);track.setController(c);Group animated=new Group();animated.addAnimationTrack(track);animated.animate(500);float[] pos=new float[3];animated.getTranslation(pos);check(Math.abs(pos[0]-5)<0.01f,"animation");
  VertexArray va=new VertexArray(3,3,2);va.set(0,3,new short[]{-1,-1,0,1,-1,0,0,1,0});short[] values=new short[9];va.get(0,3,values);check(values[3]==1,"vertex short array");
  short[] tail=new short[12];for(int i=0;i<tail.length;i++)tail[i]=123;va.get(0,3,tail);check(tail[3]==1&&tail[9]==123&&tail[11]==123,"output array tail preservation");
  float[] translation={9,9,9,123,123};animated.getTranslation(translation);check(translation[0]==5&&translation[3]==123,"float output tail preservation");
  float[] matrixTail=new float[20];matrixTail[19]=123;t.get(matrixTail);check(matrixTail[19]==123,"matrix output tail preservation");
  VertexBuffer vb=new VertexBuffer();vb.setPositions(va,1,null);vb.setDefaultColor(0xffff0000);TriangleStripArray triangles=new TriangleStripArray(0,new int[]{3});Appearance ap=new Appearance();PolygonMode pm=new PolygonMode();pm.setCulling(PolygonMode.CULL_NONE);ap.setPolygonMode(pm);
  try{pm.setCulling(-123);throw new RuntimeException("native exception missing");}catch(IllegalArgumentException expected){check(pm.getCulling()==PolygonMode.CULL_NONE,"synchronous native exception and recovery");}
  Mesh mesh=new Mesh(vb,triangles,ap);mesh.setTranslation(0,0,-3);mesh.setUserID(77);
  World world=new World();world.addChild(mesh);Camera cam=new Camera();cam.setPerspective(60,1,0.1f,100);world.addChild(cam);world.setActiveCamera(cam);Background bg=new Background();bg.setColor(0xff103050);world.setBackground(bg);check(world.find(77)==mesh,"scene object identity");Mesh duplicate=(Mesh)mesh.duplicate();check(duplicate.getVertexBuffer()==vb,"duplicate references");
  RayIntersection hit=new RayIntersection();check(world.pick(-1,0,0,0,0,0,-1,hit)&&hit.getIntersected()==mesh,"ray picking");
  result=Image.createImage(128,128);Graphics g=result.getGraphics();g.setColor(0x00ff00);g.fillRect(0,0,128,128);Graphics3D renderer=Graphics3D.getInstance();renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();int[] pixels=new int[128*128];result.getRGB(pixels,0,128,0,0,128,128);System.out.println("M3G_PIXELS center="+Integer.toHexString(pixels[64*128+64])+" corner="+Integer.toHexString(pixels[0]));check((pixels[64*128+64]&0xffffff)==0xff0000,"hardware triangle color");check((pixels[0]&0xf8fcf8)==(0x103050&0xf8fcf8),"background color");
  VertexBuffer farVB=new VertexBuffer();farVB.setPositions(va,1,null);farVB.setDefaultColor(0xff0000ff);Mesh farMesh=new Mesh(farVB,triangles,ap);farMesh.setTranslation(0,0,-4);world.addChild(farMesh);
  renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0xff0000,"depth occlusion");farMesh.setTranslation(0,0,-2);renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0x0000ff,"near depth replacement");world.removeChild(farMesh);
  // A 2D rectangle outside the Graphics clip must survive the 3D pass.
  g.setColor(0x00ff00);g.fillRect(0,0,128,128);g.setClip(16,16,96,96);renderer.bindTarget(g);renderer.clear(bg);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);check((pixels[0]&0xffffff)==0x00ff00,"2D clip preservation");
  // Texture upload + depth must replace the far blue triangle with a near green one.
  g.setClip(0,0,128,128);Image2D tex=new Image2D(Image2D.RGB,2,2,new byte[]{0,(byte)255,0,0,(byte)255,0,0,(byte)255,0,0,(byte)255,0});Texture2D texture=new Texture2D(tex);texture.setBlending(Texture2D.FUNC_REPLACE);VertexArray uv=new VertexArray(3,2,2);uv.set(0,3,new short[]{0,0,1,0,0,1});vb.setTexCoords(0,uv,1,null);ap.setTexture(0,texture);renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);check((pixels[64*128+64]&0xffffff)==0x00ff00,"textured rendering");
  // City Bloxx roof models use indexed palettes, unlike ordinary floor RGB textures.
  byte[] indices={0,1,0,1};Texture2D paletted=new Texture2D(new Image2D(Image2D.RGB,2,2,indices,new byte[]{(byte)255,0,0,0,(byte)255,0}));paletted.setBlending(Texture2D.FUNC_REPLACE);paletted.setFiltering(Texture2D.FILTER_BASE_LEVEL,Texture2D.FILTER_NEAREST);ap.setTexture(0,paletted);
  renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();int[] palettePixels=new int[128*128];result.getRGB(palettePixels,0,128,0,0,128,128);int red=0,green=0;for(int i=0;i<palettePixels.length;i++){int rgb=palettePixels[i]&0xffffff;if(rgb==0xff0000)red++;if(rgb==0x00ff00)green++;}check(red>20&&green>20,"indexed RGB texture colors");
  Texture2D paletteAlpha=new Texture2D(new Image2D(Image2D.RGBA,2,2,indices,new byte[]{(byte)255,0,0,0,0,(byte)255,0,(byte)255}));paletteAlpha.setBlending(Texture2D.FUNC_REPLACE);paletteAlpha.setFiltering(Texture2D.FILTER_BASE_LEVEL,Texture2D.FILTER_NEAREST);ap.setTexture(0,paletteAlpha);CompositingMode alphaMode=new CompositingMode();alphaMode.setAlphaThreshold(0.5f);ap.setCompositingMode(alphaMode);
  renderer.bindTarget(g);renderer.render(world);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);boolean transparent=true,opaque=true;for(int i=0;i<pixels.length;i++){if((palettePixels[i]&0xffffff)==0xff0000&&(pixels[i]&0xf8fcf8)!=(0x103050&0xf8fcf8))transparent=false;if((palettePixels[i]&0xffffff)==0x00ff00&&(pixels[i]&0xffffff)!=0x00ff00)opaque=false;}check(transparent,"indexed RGBA transparent texels");check(opaque,"indexed RGBA opaque texels");ap.setCompositingMode(null);ap.setTexture(0,texture);
  g.setColor(0x0000ff);g.fillRect(0,0,128,128);bg.setColorClearEnable(false);renderer.bindTarget(g);renderer.clear(bg);renderer.setCamera(cam,null);Transform placement=new Transform();placement.postTranslate(0,0,-3);renderer.render(mesh,placement);renderer.releaseTarget();result.getRGB(pixels,0,128,0,0,128,128);System.out.println("M3G_IMMEDIATE center="+Integer.toHexString(pixels[64*128+64])+" corner="+Integer.toHexString(pixels[0]));check((pixels[0]&0xffffff)==0x0000ff,"2D backdrop with depth-only clear");check((pixels[64*128+64]&0xffffff)==0x00ff00,"immediate textured node");bg.setColorClearEnable(true);
  // Rebind different sizes to exercise cached buffers, clip offsets and rows.
  for(int pass=0;pass<4;pass++){
   int width=pass%2==0?96:128,height=pass%2==0?80:128;
   Image alternate=Image.createImage(width,height);Graphics ag=alternate.getGraphics();
   ag.setColor(0xff00ff);ag.fillRect(0,0,width,height);ag.setClip(7,11,width-20,height-24);
   renderer.bindTarget(ag);renderer.clear(bg);renderer.releaseTarget();
   int[] alternatePixels=new int[width*height];alternate.getRGB(alternatePixels,0,width,0,0,width,height);
   check((alternatePixels[0]&0xffffff)==0xff00ff&&(alternatePixels[11*width+7]&0xf8fcf8)==(0x103050&0xf8fcf8)&&(alternatePixels[(height-1)*width+width-1]&0xffffff)==0xff00ff,"resized target clip pass "+pass);
  }
  Image2D offscreen=new Image2D(Image2D.RGB,64,64);renderer.bindTarget(offscreen);renderer.clear(bg);renderer.releaseTarget();check(offscreen.isMutable(),"Image2D offscreen target");
  try{renderer.setViewport(0,0,0,64);throw new RuntimeException("exception missing");}catch(IllegalArgumentException expected){System.out.println("M3G_OK native exception");}
  for(int i=0;i<512;i++){Group temporary=new Group();temporary.setUserID(i);if((i&63)==63)System.gc();}
  check(world.find(77)==mesh,"native ownership survives GC");
  check("1.1".equals(System.getProperty("microedition.m3g.version")),"M3G version property");
  System.out.println("M3G_SMOKE_OK");
 }
 public void pauseApp(){} public void destroyApp(boolean unconditional){}
}
