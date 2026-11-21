import java.io.InputStream;
import javax.microedition.lcdui.*;
import javax.microedition.media.*;
import javax.microedition.midlet.MIDlet;
import javax.microedition.rms.RecordStore;

/** Save only in destroyApp, then verify the record on the next process run. */
public class ExitSaveSmoke extends MIDlet {
    private Player player;
    private int previous;
    private boolean paused;
    protected void startApp() {
        try {
            RecordStore rs=RecordStore.openRecordStore("exit-save",true);
            previous=rs.getNumRecords()==0?0:rs.getRecord(1)[0]&255;
            rs.closeRecordStore();
            System.out.println("EXIT_SAVE_READ count="+previous);
            Display.getDisplay(this).setCurrent(new Canvas() {
                protected void paint(Graphics g) {
                    g.setColor(0);g.fillRect(0,0,getWidth(),getHeight());
                    g.setColor(0xffffff);g.drawString("Guide: save on exit",8,20,0);
                }
            });
            InputStream in=getClass().getResourceAsStream("/tone.mid");
            try { player=Manager.createPlayer(in,"audio/midi"); }
            finally { in.close(); }
            player.setLoopCount(-1);player.start();
            System.out.println("EXIT_SAVE_READY");
        } catch(Exception e) { e.printStackTrace();notifyDestroyed(); }
    }
    protected void pauseApp() { paused=true;System.out.println("EXIT_SAVE_PAUSE"); }
    protected void destroyApp(boolean unconditional) {
        System.out.println("EXIT_SAVE_DESTROY unconditional="+unconditional);
        try {
            if(!paused)throw new Exception("Active MIDlet not paused before destroy");
            // Exceeds the old frontend's 1s termination grace period.
            Thread.sleep(1500);
            if(player!=null)player.close();
            RecordStore rs=RecordStore.openRecordStore("exit-save",true);
            byte[] data={(byte)(previous+1)};
            if(rs.getNumRecords()==0)rs.addRecord(data,0,1);
            else rs.setRecord(1,data,0,1);
            rs.closeRecordStore();
            System.out.println("EXIT_SAVE_WRITTEN count="+(previous+1));
        } catch(Exception e) { System.out.println("EXIT_SAVE_FAILED "+e);e.printStackTrace(); }
    }
}
