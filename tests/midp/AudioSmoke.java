import java.io.*;
import java.util.Vector;
import javax.microedition.midlet.MIDlet;
import javax.microedition.media.*;
import javax.microedition.media.control.*;
public class AudioSmoke extends MIDlet implements Runnable,PlayerListener {
    private Vector ended=new Vector();private int errors;
    protected void startApp(){new Thread(this).start();}
    protected void pauseApp(){}
    protected void destroyApp(boolean force){}
    private void check(boolean value,String what)throws Exception{if(!value)throw new Exception(what);}
    public synchronized void playerUpdate(Player p,String event,Object data){if(event.equals(PlayerListener.END_OF_MEDIA))ended.addElement(p);if(event.equals(PlayerListener.ERROR))errors++;System.out.println("AUDIO_EVENT "+event+" "+data);}
    private Player open(String file,String type)throws Exception{
        InputStream in=getClass().getResourceAsStream("/"+file);check(in!=null,"Missing "+file);
        Player p;try{p=Manager.createPlayer(in,type);}finally{in.close();}
        check(p.getState()==Player.UNREALIZED,"Unrealized");p.addPlayerListener(this);p.realize();p.prefetch();check(p.getDuration()>0,"Duration "+file);return p;
    }
    private void waitEnd(Player p,long timeout)throws Exception{long end=System.currentTimeMillis()+timeout;while(!ended.contains(p)&&System.currentTimeMillis()<end)Thread.sleep(20);check(ended.contains(p),"END_OF_MEDIA timeout");check(p.getState()==Player.PREFETCHED,"End state");}
    private void soundBank()throws Exception {
        // Diamond Rush realizes 21 MIDI players, more than the 16 SDL channels.
        Player[] bank=new Player[21];
        try {
            for(int i=0;i<bank.length;i++) {
                InputStream in=getClass().getResourceAsStream("/tone.mid");
                try{bank[i]=Manager.createPlayer(in,"audio/midi");}finally{in.close();}
                bank[i].addPlayerListener(this);bank[i].realize();
                check(bank[i].getState()==Player.REALIZED,"Bank realize "+i);
                ((VolumeControl)bank[i].getControl("VolumeControl")).setLevel(75);
            }
            for(int i=bank.length-1;i>=16;i--) {
                Player p=bank[i];p.prefetch();p.start();Thread.sleep(150);
                check(p.getMediaTime()>0,"Late bank entry silent "+i);
                p.stop();long position=p.getMediaTime();p.deallocate();
                check(p.getState()==Player.REALIZED,"Bank deallocate "+i);
                p.prefetch();check(p.getMediaTime()==position,"Bank saved position "+i);
                p.setMediaTime(0);p.start();Thread.sleep(100);
                check(p.getMediaTime()>0,"Bank restart silent "+i);p.deallocate();
            }
            System.out.println("AUDIO_SOUND_BANK_OK realized=21 lateEntries=5");
        }finally{for(int i=0;i<bank.length;i++)if(bank[i]!=null)bank[i].close();}
    }
    public void run(){Player current=null,other=null;try{
        check(Manager.getSupportedContentTypes(null).length>=4,"Supported types");
        String[] files={"tone.wav","tone.mp3","tone.mid","tone.ogg","tone.amr"};
        for(int i=0;i<files.length;i++){
            current=open(files[i],null);if(files[i].endsWith(".amr"))check("audio/amr".equals(current.getContentType()),"AMR detection");VolumeControl v=(VolumeControl)current.getControl("VolumeControl");check(v!=null,"Volume control");check(v.setLevel(200)==100&&v.setLevel(-1)==0,"Volume clamp");v.setLevel(65);v.setMute(true);check(v.isMuted(),"Mute");v.setMute(false);
            current.start();Thread.sleep(240);long before=current.getMediaTime();check(before>0,"Time advancing");current.stop();long stopped=current.getMediaTime();Thread.sleep(160);check(current.getMediaTime()==stopped,"Stopped time advancing");check(ended.indexOf(current)<0,"Premature end");
            long seek=current.setMediaTime(100000);check(seek>=99000&&seek<=101000,"Seek");current.start();waitEnd(current,7000);
            ended.removeElement(current);current.setLoopCount(2);current.setMediaTime(0);long started=System.currentTimeMillis();current.start();waitEnd(current,10000);check(System.currentTimeMillis()-started>=current.getDuration()/1000*2-150,"Loop too short");
            current.deallocate();check(current.getState()==Player.REALIZED,"Deallocate state");current.prefetch();current.setLoopCount(-1);current.setMediaTime(0);ended.removeElement(current);current.start();Thread.sleep(150);current.stop();current.close();check(current.getState()==Player.CLOSED,"Closed state");
            try{current.start();throw new Exception("Closed player started");}catch(IllegalStateException expected){}
            System.out.println("AUDIO_FORMAT_OK "+files[i]);current=null;
        }
        current=open("tone.mid","audio/midi");other=open("tone.amr","audio/amr");current.setLoopCount(-1);other.setLoopCount(-1);current.start();other.start();Manager.playTone(76,180,50);Thread.sleep(650);check(current.getState()==Player.STARTED&&other.getState()==Player.STARTED,"Concurrent players");current.close();other.close();current=other=null;System.out.println("AUDIO_MIX_OK");
        current=Manager.createPlayer(Manager.TONE_DEVICE_LOCATOR);current.realize();ToneControl tone=(ToneControl)current.getControl("ToneControl");check(tone!=null,"ToneControl");tone.setSequence(new byte[]{-2,1,-3,60,-4,64,-5,0,60,8,64,8,-6,0,-7,0,-9,2,67,8,-1,8});current.addPlayerListener(this);current.prefetch();current.start();waitEnd(current,5000);current.close();current=null;System.out.println("AUDIO_SEQUENCE_OK");
        current=Manager.createPlayer(new ByteArrayInputStream(new byte[]{1,2,3,4}),"audio/amr");try{current.prefetch();throw new Exception("Invalid media accepted");}catch(MediaException expected){}current.close();current=null;
        current=Manager.createPlayer(new ByteArrayInputStream(new byte[]{-2,1,60,8}),"audio/x-tone-seq");current.prefetch();check(current.getDuration()>0,"Tone stream duration");current.close();current=null;
        // Closing from a playback callback must not deadlock the VM.
        final Player callback=open("tone.wav",null);callback.addPlayerListener(new PlayerListener(){public void playerUpdate(Player p,String e,Object d){if(e.equals(PlayerListener.END_OF_MEDIA))p.close();}});callback.start();long deadline=System.currentTimeMillis()+4000;while(callback.getState()!=Player.CLOSED&&System.currentTimeMillis()<deadline)Thread.sleep(20);check(callback.getState()==Player.CLOSED,"Callback close deadlock");
        current=Manager.createPlayer("resource:/tone.wav");current.prefetch();current.start();Thread.sleep(150);current.close();current=null;System.out.println("AUDIO_LOCATOR_OK");
        soundBank();
        check(errors==0,"Playback errors");System.out.println("MIDP_AUDIO_OK");
    }catch(Throwable t){System.out.println("MIDP_AUDIO_FAILED "+t);t.printStackTrace();}finally{if(current!=null)current.close();if(other!=null)other.close();notifyDestroyed();}}
}
