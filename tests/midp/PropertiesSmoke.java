import javax.microedition.midlet.MIDlet;
import java.io.ByteArrayInputStream;
import java.io.InputStreamReader;
public class PropertiesSmoke extends MIDlet {
    protected void startApp() {
        try {
            String[] names={"microedition.platform","microedition.profiles","microedition.configuration","microedition.locale","microedition.encoding"};
            String[] expected={"GenericMIDP","MIDP-2.0","CLDC-1.1",null,"UTF-8"};
            for(int i=0;i<names.length;i++){
                String value=System.getProperty(names[i]);System.out.println("PROPERTY "+names[i]+"="+value);
                if(expected[i]!=null&&!expected[i].equals(value))throw new Exception(names[i]+"="+value);
                if(i==3&&!"zh-CN".equals(value)&&!"en-US".equals(value))throw new Exception("Locale: "+value);
            }
            String sample="\u4e2d\u6587";byte[] bytes=sample.getBytes();
            if(bytes.length!=6)throw new Exception("UTF-8 default byte count="+bytes.length);
            InputStreamReader reader=new InputStreamReader(new ByteArrayInputStream(bytes));
            if(reader.read()!='\u4e2d'||reader.read()!='\u6587'||reader.read()!=-1)throw new Exception("Default UTF-8 reader");
            reader.close();
            byte[] mixed = {(byte)0xe4, '}', '{', '4', '0', '}',
                            (byte)0xf4, '{', '8', '}',
                            (byte)0xf0, (byte)0x9f, (byte)0x98, (byte)0x80,
                            (byte)0xf7, (byte)0xbf, (byte)0xbf, (byte)0xbf};
            String decoded = "\ufffd}{40}\ufffd{8}\ud83d\ude00\ufffd";
            if (!decoded.equals(new String(mixed, "UTF-8")) ||
                    !decoded.equals(new String(mixed))) {
                throw new Exception("Malformed UTF-8 recovery");
            }
            reader = new InputStreamReader(new ByteArrayInputStream(mixed), "UTF-8");
            char[] output = new char[decoded.length()];
            if (reader.read(output) != output.length ||
                    !decoded.equals(new String(output)) || reader.read() != -1) {
                throw new Exception("Malformed UTF-8 stream recovery");
            }
            reader.close();
            System.out.println("PROPERTY_UTF8_RECOVERY_OK");
            long totalMemory = Runtime.getRuntime().totalMemory();
            if (totalMemory != 7L * 1024 * 1024) {
                throw new Exception("Reported heap size: " + totalMemory);
            }
            System.out.println("PROPERTY_UTF8_OK \u4e2d\u6587");
            System.out.println("MIDP_PROPERTIES_OK locale="+System.getProperty("microedition.locale"));
        }catch(Throwable t){System.out.println("MIDP_PROPERTIES_FAILED "+t);t.printStackTrace();}
        notifyDestroyed();
    }
    protected void pauseApp(){}
    protected void destroyApp(boolean unconditional){}
}
