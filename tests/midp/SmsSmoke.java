import java.io.IOException;
import javax.microedition.io.Connector;
import javax.microedition.midlet.MIDlet;
import javax.wireless.messaging.BinaryMessage;
import javax.wireless.messaging.MessageConnection;
import javax.wireless.messaging.TextMessage;

public final class SmsSmoke extends MIDlet {
    private static final String ADDRESS = "sms://+12025550123";

    private static void check(boolean condition, String description) throws Exception {
        if (!condition) throw new Exception(description);
    }

    protected void startApp() {
        try {
            MessageConnection client = (MessageConnection)Connector.open(ADDRESS);
            TextMessage text;
            try {
                text = (TextMessage)client.newMessage(MessageConnection.TEXT_MESSAGE);
                check(ADDRESS.equals(text.getAddress()), "default address");
                text.setPayloadText("\u77ed\u4fe1 compatibility test");
                check(client.numberOfSegments(text) == 1, "text segments");
                client.send(text);

                BinaryMessage binary = (BinaryMessage)client.newMessage(
                    MessageConnection.BINARY_MESSAGE, ADDRESS + ":6222");
                binary.setPayloadData(new byte[141]);
                check(client.numberOfSegments(binary) == 2, "binary segments");
                client.send(binary);
            } finally {
                client.close();
            }

            try {
                client.send(text);
                throw new Exception("send on a closed connection succeeded");
            } catch (IOException expected) {}

            MessageConnection server = (MessageConnection)Connector.open("sms://:6222");
            try {
                TextMessage explicit = (TextMessage)server.newMessage(MessageConnection.TEXT_MESSAGE);
                check(explicit.getAddress() == null, "server has no default destination");
                explicit.setAddress(ADDRESS);
                explicit.setPayloadText("offline");
                server.send(explicit);
                try {
                    server.receive();
                    throw new Exception("Unexpected incoming message");
                } catch (IOException expected) {}
            } finally {
                server.close();
            }
            System.out.println("MIDP_SMS_SMOKE_OK text binary server offline close");
        } catch (Throwable failure) {
            System.out.println("MIDP_SMS_SMOKE_FAILED " + failure);
            failure.printStackTrace();
        } finally {
            notifyDestroyed();
        }
    }

    protected void pauseApp() {}
    protected void destroyApp(boolean unconditional) {}
}
