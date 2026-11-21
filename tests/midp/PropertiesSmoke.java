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
            System.out.println("PROPERTY_UTF8_OK \u4e2d\u6587");
            System.out.println("MIDP_PROPERTIES_OK locale="+System.getProperty("microedition.locale"));
        }catch(Throwable t){System.out.println("MIDP_PROPERTIES_FAILED "+t);t.printStackTrace();}
        notifyDestroyed();
    }
    protected void pauseApp(){}
    protected void destroyApp(boolean unconditional){}
}
