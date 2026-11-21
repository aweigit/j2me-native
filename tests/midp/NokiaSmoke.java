import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
import javax.microedition.lcdui.game.Sprite;
import com.nokia.mid.ui.*;
public class NokiaSmoke extends MIDlet {
    private void pixel(Image image,int x,int y,int color) throws Exception {
        int[] p=new int[1];image.getRGB(p,0,1,x,y,1,1);
        if((p[0]&0xffffff)!=(color&0xffffff))throw new Exception("Pixel at "+x+","+y+": "+Integer.toHexString(p[0]));
    }
    private void rotatedAnchors() throws Exception {
        Image source=Image.createRGBImage(new int[]{
            0xffff0000,0xff00ff00,0xff0000ff,0xffffffff,0xffffff00,0xff00ffff
        },3,2,true);
        int[] transforms={Sprite.TRANS_ROT90,Sprite.TRANS_ROT270,
                          Sprite.TRANS_MIRROR_ROT90,Sprite.TRANS_MIRROR_ROT270};
        int[] anchors={Graphics.TOP|Graphics.RIGHT,Graphics.BOTTOM|Graphics.LEFT,
                       Graphics.HCENTER|Graphics.VCENTER};
        for(int i=0;i<transforms.length;i++) {
            Image rotated=Image.createImage(source,0,0,3,2,transforms[i]);
            for(int j=0;j<anchors.length;j++) {
                Image actual=Image.createImage(8,8);
                Image reference=Image.createImage(8,8);
                actual.getGraphics().drawRegion(source,0,0,3,2,transforms[i],4,4,anchors[j]);
                reference.getGraphics().drawImage(rotated,4,4,anchors[j]);
                int[] expected=new int[64];
                reference.getRGB(expected,0,8,0,0,8,8);
                int[] pixels=new int[64];
                actual.getRGB(pixels,0,8,0,0,8,8);
                for(int k=0;k<pixels.length;k++) {
                    if(pixels[k]!=expected[k])throw new Exception("Rotated region anchor: "+transforms[i]+"/"+anchors[j]);
                }
            }
        }
        System.out.println("MIDP_ROTATED_ANCHORS_OK");
    }
    protected void startApp() {
        try {
            Image image=Image.createImage(8,8);
            DirectGraphics dg=DirectUtils.getDirectGraphics(image.getGraphics());
            dg.fillTriangle(0,0,6,0,0,6,0xffff0000);pixel(image,1,1,0xff0000);
            dg.fillPolygon(new int[]{2,7,7,2},0,new int[]{2,2,7,7},0,4,0xff00ff00);pixel(image,3,3,0x00ff00);
            dg.drawPixels(new short[]{(short)0xf00f,(short)0xffff},true,0,2,0,7,2,1,0,DirectGraphics.TYPE_USHORT_4444_ARGB);
            pixel(image,0,7,0x0000ff);pixel(image,1,7,0xffffff);
            Image two=Image.createRGBImage(new int[]{0xffff0000,0xff0000ff},2,1,true);
            dg.drawImage(two,4,0,Graphics.TOP|Graphics.LEFT,DirectGraphics.ROTATE_90);
            pixel(image,4,0,0x0000ff);pixel(image,4,1,0xff0000);
            rotatedAnchors();
            FullCanvas canvas=new FullCanvas(){protected void paint(Graphics g){}};
            System.out.println("NOKIA_GRAPHICS_OK "+canvas.getWidth()+"x"+canvas.getHeight());
        }catch(Throwable t){System.out.println("NOKIA_GRAPHICS_FAILED "+t);t.printStackTrace();}
        notifyDestroyed();
    }
    protected void pauseApp(){}
    protected void destroyApp(boolean unconditional){}
}
