/* TrimUI MMAPI audio player. Device access lives exclusively in SDL2. */
package javax.microedition.media;

import java.io.*;
import java.util.Vector;
import javax.microedition.media.control.*;

final class SDLPlayer implements Player, VolumeControl, ToneControl {
    private static final int START=2, STOP=3, SEEK=4, VOLUME=5, CLOSE=6,
        POSITION=7, STATUS=8, DURATION=9;
    private static final Vector players=new Vector(), events=new Vector();
    private static Thread worker;
    private final Vector listeners=new Vector();
    private byte[] data;
    private String type;
    private final boolean tone;
    private int state=UNREALIZED, handle=-1, level=100, loops=1;
    private boolean muted;
    private long position, duration=TIME_UNKNOWN;

    SDLPlayer(InputStream stream,String contentType) throws IOException,MediaException {
        tone=stream==null || "audio/x-tone-seq".equals(contentType);
        type=contentType==null?"application/octet-stream":contentType;
        if(stream!=null) {
            ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] buffer=new byte[4096];int n;
            while((n=stream.read(buffer))!=-1) {
                if(n==0){int b=stream.read();if(b<0)break;out.write(b);}
                else out.write(buffer,0,n);
                if(out.size()>8*1024*1024)throw new MediaException("Audio exceeds 8 MiB");
            }
            data=out.toByteArray();
            if(tone)data=new ToneSequence(data).midi();
            if(data.length==0)throw new MediaException("Empty audio stream");
            if(data.length>=4 && !tone) {
                if(data[0]=='M'&&data[1]=='T'&&data[2]=='h'&&data[3]=='d')type="audio/midi";
                else if(data[0]=='R'&&data[1]=='I'&&data[2]=='F'&&data[3]=='F')type="audio/x-wav";
                else if(data[0]=='O'&&data[1]=='g'&&data[2]=='g'&&data[3]=='S')type="audio/ogg";
                else if(data.length>=6&&data[0]=='#'&&data[1]=='!'&&data[2]=='A'&&data[3]=='M'&&data[4]=='R'&&data[5]=='\n')type="audio/amr";
                else if((data[0]=='I'&&data[1]=='D'&&data[2]=='3')||((data[0]&255)==255&&(data[1]&224)==224))type="audio/mpeg";
            }
        }
    }
    private void check(){if(state==CLOSED)throw new IllegalStateException("Player closed");}
    private void available()throws MediaException {
        if(handle<0&&data!=null) {
            handle=open0(data);if(handle<0)throw new MediaException("Unsupported audio, resource limit, or SDL unavailable");
            long oldDuration=duration;duration=(long)command0(handle,DURATION,0)*1000;
            if(duration!=oldDuration)event(PlayerListener.DURATION_UPDATED,new Long(duration));
            command0(handle,VOLUME,muted?0:level);
            if(position>0)command0(handle,SEEK,(int)(position/1000));
        }
    }
    /* REALIZED exposes metadata and controls without reserving a playback
     * channel. Games may realize an entire sound bank before playing any of it.
     * SDL resources are acquired by prefetch() and released by deallocate(). */
    public synchronized void realize()throws MediaException{check();if(state<REALIZED)state=REALIZED;}
    public synchronized void prefetch()throws MediaException{check();realize();available();if(state< PREFETCHED)state=PREFETCHED;}
    public synchronized void start()throws MediaException {
        check();if(state==STARTED)return;prefetch();
        if(handle<0){duration=position=0;state=PREFETCHED;event(PlayerListener.STARTED,new Long(0));event(PlayerListener.END_OF_MEDIA,new Long(0));return;}
        if(command0(handle,START,loops)<0)throw new MediaException("Cannot start SDL audio");
        state=STARTED;event(PlayerListener.STARTED,new Long(getMediaTime()));watch();
    }
    public synchronized void stop()throws MediaException {
        check();if(state!=STARTED)return;command0(handle,STOP,0);position=getMediaTime();state=PREFETCHED;
        unwatch();event(PlayerListener.STOPPED,new Long(position));
    }
    public synchronized void deallocate(){check();try{stop();}catch(MediaException e){}if(handle>0){position=getMediaTime();command0(handle,CLOSE,0);handle=-1;}if(state>REALIZED)state=REALIZED;unwatch();}
    public synchronized void close(){if(state==CLOSED)return;if(handle>0)command0(handle,CLOSE,0);handle=-1;state=CLOSED;data=null;unwatch();event(PlayerListener.CLOSED,null);}
    public synchronized long setMediaTime(long now)throws MediaException {
        check();if(state==UNREALIZED)throw new IllegalStateException("Player unrealized");
        if(now<0)now=0;if(duration>=0&&now>duration)now=duration;
        if(handle>0){int ms=command0(handle,SEEK,(int)Math.min(now/1000,2147483647L));if(ms<0)throw new MediaException("Cannot seek");now=(long)ms*1000;}
        position=now;return now;
    }
    public synchronized long getMediaTime(){check();if(handle>0)position=(long)command0(handle,POSITION,0)*1000;return position;}
    public synchronized int getState(){return state;}
    public synchronized long getDuration(){check();return tone&&data==null?0:duration;}
    public synchronized String getContentType(){check();if(state==UNREALIZED)throw new IllegalStateException("Player unrealized");return type;}
    public synchronized void setLoopCount(int count){check();if(count==0||count< -1)throw new IllegalArgumentException();if(state==STARTED)throw new IllegalStateException("Player started");loops=count;}
    public synchronized void addPlayerListener(PlayerListener l){check();if(l!=null&&!listeners.contains(l))listeners.addElement(l);}
    public synchronized void removePlayerListener(PlayerListener l){check();listeners.removeElement(l);}
    public synchronized Control getControl(String name){check();if(state==UNREALIZED)throw new IllegalStateException("Player unrealized");if(name==null)throw new IllegalArgumentException();if(name.equals("VolumeControl")||name.equals("javax.microedition.media.control.VolumeControl"))return this;if(tone&&(name.equals("ToneControl")||name.equals("javax.microedition.media.control.ToneControl")))return this;return null;}
    public synchronized Control[] getControls(){check();if(state==UNREALIZED)throw new IllegalStateException("Player unrealized");return new Control[]{this};}
    public synchronized void setMute(boolean mute){check();muted=mute;volume();}
    public synchronized boolean isMuted(){check();return muted;}
    public synchronized int setLevel(int value){check();level=value<0?0:value>100?100:value;volume();return level;}
    public synchronized int getLevel(){check();return level;}
    private void volume(){if(handle>0)command0(handle,VOLUME,muted?0:level);event(PlayerListener.VOLUME_CHANGED,this);}
    public synchronized void setSequence(byte[] sequence) {
        check();if(!tone)throw new IllegalStateException();if(state>=PREFETCHED)throw new IllegalStateException("Tone player prefetched");
        if(sequence==null)throw new IllegalArgumentException();
        byte[] midi=new ToneSequence(sequence).midi();
        if(handle>0)command0(handle,CLOSE,0);handle=-1;data=midi;position=0;duration=TIME_UNKNOWN;
    }
    private void watch(){synchronized(players){if(!players.contains(this))players.addElement(this);ensureWorker();}}
    private void unwatch(){synchronized(players){players.removeElement(this);}}
    private void event(String name,Object value){synchronized(players){events.addElement(new Object[]{this,name,value});ensureWorker();}}
    private static void ensureWorker(){if(worker==null){worker=new Thread(new Runnable(){public void run(){pump();}});worker.start();}}
    private static void pump(){
        for(;;){Object[] ps,es;synchronized(players){
            if(players.isEmpty()&&events.isEmpty()){worker=null;return;}
            ps=new Object[players.size()];players.copyInto(ps);es=new Object[events.size()];events.copyInto(es);events.removeAllElements();
        }
        for(int i=0;i<ps.length;i++){SDLPlayer p=(SDLPlayer)ps[i];synchronized(p){
            if(p.state==STARTED&&p.handle>0&&command0(p.handle,STATUS,0)==2){p.position=p.getMediaTime();p.state=PREFETCHED;p.unwatch();p.event(PlayerListener.END_OF_MEDIA,new Long(p.position));}
        }}
        for(int i=0;i<es.length;i++){Object[] e=(Object[])es[i];SDLPlayer p=(SDLPlayer)e[0];Object[] ls;
            synchronized(p){ls=new Object[p.listeners.size()];p.listeners.copyInto(ls);}
            for(int j=0;j<ls.length;j++)try{((PlayerListener)ls[j]).playerUpdate(p,(String)e[1],e[2]);}catch(Throwable t){System.err.println("MMAPI listener: "+t);}
        }
        try{Thread.sleep(20);}catch(InterruptedException e){}
        }
    }
    private static native int open0(byte[] encoded);
    private static native int command0(int handle,int operation,int argument);

    /* MIDP ToneControl -> a standard MIDI track, including blocks and repeats. */
    private static final class ToneSequence {
        byte[] seq;int[] blocks=new int[128];int resolution=64,velocity=127,steps;ByteArrayOutputStream track=new ByteArrayOutputStream();
        ToneSequence(byte[] s){seq=s;for(int i=0;i<128;i++)blocks[i]=-1;}
        void fail(){throw new IllegalArgumentException("Invalid tone sequence");}
        void vlq(int n){int v=n&127;while((n>>>=7)>0)v=(v<<8)|((n&127)|128);for(;;){track.write(v&255);if((v&128)==0)break;v>>>=8;}}
        void tempo(int bpm){track.write(0);track.write(255);track.write(81);track.write(3);int us=60000000/bpm;track.write(us>>16);track.write(us>>8);track.write(us);}
        void note(int key,int duration){if(key< -1||key>127||duration<1||duration>127)fail();track.write(0);track.write(144);track.write(key<0?0:key);track.write(key<0?0:velocity);vlq(duration*4*64/resolution);track.write(128);track.write(key<0?0:key);track.write(0);}
        int run(int pos,int depth,boolean block){if(depth>16)fail();while(pos<seq.length){if(++steps>65536||pos+1>=seq.length)fail();int tag=seq[pos++],arg=seq[pos++]&255;
            if(tag>=-1){note(tag,arg);continue;}
            switch(tag){
            case -3:if(arg<5||arg>127)fail();tempo(arg*4);break;
            case -4:if(arg<1||arg>127)fail();resolution=arg;break;
            case -5:if(arg>127||block)fail();blocks[arg]=pos;while(pos+1<seq.length&&seq[pos]!=-6)pos+=2;if(pos+1>=seq.length||(seq[pos+1]&255)!=arg)fail();pos+=2;break;
            case -6:if(!block)fail();return pos;
            case -7:if(arg>127||blocks[arg]<0)fail();run(blocks[arg],depth+1,true);break;
            case -8:if(arg>100)fail();velocity=arg*127/100;break;
            case -9:if(arg<2||arg>127||pos+1>=seq.length)fail();int key=seq[pos++],duration=seq[pos++]&255;for(int i=0;i<arg;i++)note(key,duration);break;
            default:fail();
            }
        }if(block)fail();return pos;}
        byte[] midi(){if(seq.length<2||seq[0]!=-2||seq[1]!=1)fail();tempo(120);run(2,0,false);track.write(0);track.write(255);track.write(47);track.write(0);byte[] t=track.toByteArray();ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] header={77,84,104,100,0,0,0,6,0,0,0,1,0,64,77,84,114,107};out.write(header,0,header.length);int len=t.length;out.write(len>>24);out.write(len>>16);out.write(len>>8);out.write(len);out.write(t,0,t.length);return out.toByteArray();}
    }
}
