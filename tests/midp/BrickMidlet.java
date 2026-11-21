import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.*;
import javax.microedition.rms.*;
public class BrickMidlet extends MIDlet implements Runnable {
    private volatile boolean keySeen;
    private final TestCanvas canvas = new TestCanvas();
    private class TestCanvas extends Canvas {
        protected void paint(Graphics g) {
            int w=getWidth(),h=getHeight();
            g.setColor(0x14243b);g.fillRect(0,0,w,h);
            g.setColor(0x45d6b0);g.fillRect(10,12,w-20,48);
            g.setColor(0x000000);g.drawString("phoneME / SDL2",w/2,27,Graphics.TOP|Graphics.HCENTER);
            g.setColor(0xffffff);g.drawString("TrimUI Brick",w/2,84,Graphics.TOP|Graphics.HCENTER);
            g.drawString(w+" x "+h,w/2,112,Graphics.TOP|Graphics.HCENTER);
            g.drawString(keySeen?"Input: OK":"Press a direction",w/2,145,Graphics.TOP|Graphics.HCENTER);
            for(int i=0;i<6;i++){ g.setColor((i%3==0?0xff0000:0)|(i%3==1?0x00ff00:0)|(i%3==2?0x0000ff:0));g.fillRect(10+i*(w-20)/6,h-70,(w-20)/6,35); }
            System.out.println("MIDP_PAINT_OK "+w+"x"+h);
        }
        protected void keyPressed(int key){keySeen=true;System.out.println("MIDP_KEY_OK "+key);repaint();}
    }
    protected void startApp() {
        canvas.setFullScreenMode(true);
        Display.getDisplay(this).setCurrent(canvas);
        new Thread(this).start();
    }
    public void run() {
        try {
            if(getAppProperty("MIDlet-Name")==null||getAppProperty("MIDlet-Version")==null)
                throw new Exception("Missing Manifest properties");
            System.out.println("MIDP_METADATA_OK "+getAppProperty("MIDlet-Name")+" "+getAppProperty("MIDlet-Version"));
            RecordStore r=RecordStore.openRecordStore("BrickSmoke",true);
            int id=r.addRecord(new byte[]{7,8,9},0,3);
            if(r.getRecord(id)[1]!=8)throw new Exception("RMS");System.out.println("MIDP_RMS_COUNT "+r.getNumRecords());r.closeRecordStore();
            System.out.println("MIDP_RMS_OK");
            Thread.sleep(600);
            System.out.println("MIDP_SOUND_REQUEST "+AlertType.INFO.playSound(Display.getDisplay(this)));
            Thread.sleep(3200);
            System.out.println(keySeen?"BRICK_MIDP_SMOKE_OK":"BRICK_MIDP_NO_INPUT");
        }catch(Exception e){e.printStackTrace();System.out.println("BRICK_MIDP_SMOKE_FAILED");}
        notifyDestroyed();
    }
    protected void pauseApp() {}
    protected void destroyApp(boolean unconditional) {}
}
