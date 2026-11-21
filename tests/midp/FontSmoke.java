import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
public class FontSmoke extends MIDlet implements Runnable {
    private boolean ok;
    protected void startApp() {
        try {
            Font small=Font.getFont(Font.FACE_SYSTEM,Font.STYLE_PLAIN,Font.SIZE_SMALL);
            Font medium=Font.getFont(Font.FACE_SYSTEM,Font.STYLE_PLAIN,Font.SIZE_MEDIUM);
            Font large=Font.getFont(Font.FACE_SYSTEM,Font.STYLE_BOLD|Font.STYLE_ITALIC|Font.STYLE_UNDERLINED,Font.SIZE_LARGE);
            if(small.charWidth('中')<10||small.stringWidth("中文")!=small.charWidth('中')+small.charWidth('文'))throw new Exception("CJK metrics");
            if(medium.getHeight()<=small.getHeight()||large.getHeight()<=medium.getHeight())throw new Exception("Font sizes");
            Image im=Image.createImage(64,32);Graphics g=im.getGraphics();g.setColor(0);g.fillRect(0,0,64,32);g.setColor(0xffffff);g.setFont(medium);g.drawString("中文",0,0,Graphics.TOP|Graphics.LEFT);
            int[] pixels=new int[64*32];im.getRGB(pixels,0,64,0,0,64,32);int lit=0;for(int i=0;i<pixels.length;i++)if((pixels[i]&0xffffff)!=0)lit++;
            if(lit<40)throw new Exception("No CJK glyph pixels");
            g.setClip(60,28,4,4);g.drawString("中文",-10,-10,Graphics.TOP|Graphics.LEFT);
            int[] clipped=new int[pixels.length];im.getRGB(clipped,0,64,0,0,64,32);for(int i=0;i<pixels.length;i++)if(pixels[i]!=clipped[i])throw new Exception("Text clip");
            Image colored=Image.createImage(32,32);Graphics cg=colored.getGraphics();cg.setColor(0);cg.fillRect(0,0,32,32);cg.setFont(medium);cg.setColor(0x00ff00);cg.drawString("中",0,0,Graphics.TOP|Graphics.LEFT);
            int[] colorPixels=new int[32*32];colored.getRGB(colorPixels,0,32,0,0,32,32);int green=0;
            for(int i=0;i<colorPixels.length;i++){if((colorPixels[i]&0xff00ff)!=0)throw new Exception("Font RGB565 color");if((colorPixels[i]&0x00ff00)!=0)green++;}
            if(green<20)throw new Exception("No colored glyph");
            ok=true;System.out.println("MIDP_CJK_OK small="+small.getHeight()+" medium="+medium.getHeight()+" large="+large.getHeight()+" pixels="+lit);
            Canvas canvas=new Canvas(){protected void paint(Graphics graphics){
                graphics.setColor(0x14243b);graphics.fillRect(0,0,getWidth(),getHeight());graphics.setColor(0x45d6b0);
                graphics.setFont(Font.getFont(Font.FACE_SYSTEM,Font.STYLE_BOLD,Font.SIZE_LARGE));graphics.drawString("MiSans 中文字体",getWidth()/2,20,Graphics.TOP|Graphics.HCENTER);
                graphics.setColor(0xffffff);graphics.setFont(Font.getFont(Font.FACE_SYSTEM,Font.STYLE_PLAIN,Font.SIZE_SMALL));graphics.drawString("小号：开始游戏 / 存档",10,85,Graphics.TOP|Graphics.LEFT);
                graphics.setFont(Font.getFont(Font.FACE_SYSTEM,Font.STYLE_PLAIN,Font.SIZE_MEDIUM));graphics.drawString("中号：游戏设置",10,130,Graphics.TOP|Graphics.LEFT);
                graphics.setFont(Font.getFont(Font.FACE_SYSTEM,Font.STYLE_BOLD|Font.STYLE_ITALIC|Font.STYLE_UNDERLINED,Font.SIZE_LARGE));graphics.drawString("大号：按键配置",10,180,Graphics.TOP|Graphics.LEFT);
                graphics.setFont(Font.getDefaultFont());graphics.drawString("phoneME + SDL2",getWidth()/2,getHeight()-20,Graphics.BOTTOM|Graphics.HCENTER);
            }};canvas.setFullScreenMode(true);Display.getDisplay(this).setCurrent(canvas);
        }catch(Throwable t){System.out.println("MIDP_CJK_FAILED "+t);t.printStackTrace();}
        new Thread(this).start();
    }
    public void run(){try{Thread.sleep(ok?2400:100);}catch(Exception e){}notifyDestroyed();}
    protected void pauseApp(){}
    protected void destroyApp(boolean unconditional){}
}
