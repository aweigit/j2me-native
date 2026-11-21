package com.sun.midp.io.j2me.sms;

import com.sun.cldc.io.ConnectionBaseInterface;
import java.io.IOException;
import javax.microedition.io.Connection;
import javax.microedition.io.Connector;
import javax.wireless.messaging.BinaryMessage;
import javax.wireless.messaging.Message;
import javax.wireless.messaging.MessageConnection;
import javax.wireless.messaging.MessageListener;
import javax.wireless.messaging.TextMessage;

/** An offline SMS connection for game compatibility. Outbound sends are
 * acknowledged locally and there is no inbound message source. */
public final class Protocol implements ConnectionBaseInterface, MessageConnection {
    private static final String PREFIX = "sms://";
    private String defaultAddress;
    private int mode;
    private boolean open;

    /** Validate the endpoint and return whether it includes a phone number. */
    private static boolean hasDestination(String address) {
        if (address == null || !address.startsWith(PREFIX) || address.length() == PREFIX.length()) {
            throw new IllegalArgumentException("Expected an SMS address");
        }
        int start = PREFIX.length();
        int separator = address.indexOf(':', start);
        int end = separator < 0 ? address.length() : separator;
        if (separator >= 0) {
            int port = Integer.parseInt(address.substring(separator + 1));
            if (port < 0 || port > 65535) throw new IllegalArgumentException("Invalid SMS port");
        }
        if (start == end) return false;
        if (address.charAt(start) == '+') start++;
        if (start == end) throw new IllegalArgumentException("Missing phone number");
        for (int i = start; i < end; i++) {
            char digit = address.charAt(i);
            if (digit < '0' || digit > '9') throw new IllegalArgumentException("Invalid phone number");
        }
        return true;
    }

    public synchronized Connection openPrim(String name, int mode, boolean timeouts) {
        String address = "sms:" + name;
        boolean client = hasDestination(address);
        if (mode == Connector.READ && client) {
            throw new IllegalArgumentException("Cannot read on a client SMS connection");
        }
        defaultAddress = client ? address : null;
        this.mode = mode;
        open = true;
        return this;
    }

    public synchronized Message newMessage(String type) {
        return newMessage(type, (mode & Connector.WRITE) != 0 ? defaultAddress : null);
    }

    public Message newMessage(String type, String address) {
        if (TEXT_MESSAGE.equals(type)) {
            return new TextObject(address);
        }
        if (BINARY_MESSAGE.equals(type)) {
            return new BinaryObject(address);
        }
        throw new IllegalArgumentException("Unsupported SMS message type");
    }

    public synchronized void send(Message message) throws IOException {
        ensureOpen();
        if ((mode & Connector.WRITE) == 0) {
            throw new IOException("SMS connection is read only");
        }
        if (message == null) {
            throw new NullPointerException();
        }
        if (!(message instanceof TextMessage) && !(message instanceof BinaryMessage)) {
            throw new IllegalArgumentException("Unsupported SMS message type");
        }
        String address = message.getAddress();
        if (!hasDestination(address == null ? defaultAddress : address)) {
            throw new IllegalArgumentException("Missing SMS destination");
        }
        System.out.println("SMS_SEND_SIMULATED");
    }

    public synchronized Message receive() throws IOException {
        ensureOpen();
        throw new IOException("Incoming SMS is unavailable offline");
    }

    public synchronized void setMessageListener(MessageListener listener) throws IOException {
        ensureOpen();
    }

    public synchronized int numberOfSegments(Message message) {
        int length;
        int single = 140;
        int overhead = 7;
        String address = message.getAddress();
        if (address == null) address = defaultAddress;
        boolean hasPort = address != null && address.indexOf(':', PREFIX.length()) != -1;
        int portOverhead = 6;

        if (message instanceof TextMessage) {
            String text = ((TextMessage)message).getPayloadText();
            if (text == null) return 0;
            byte[] unicode = TextEncoder.toByteArray(text);
            byte[] gsm = TextEncoder.encode(unicode);
            if (gsm != null) {
                length = gsm.length;
                single = 160;
                portOverhead = 7;
            } else {
                length = unicode.length;
            }
            overhead = 8;
        } else if (message instanceof BinaryMessage) {
            byte[] data = ((BinaryMessage)message).getPayloadData();
            if (data == null) return 0;
            length = data.length;
        } else {
            throw new IllegalArgumentException("Unsupported SMS message type");
        }

        if (hasPort) single -= portOverhead;
        if (length <= single) return 1;
        int segment = single - overhead;
        return length > segment * 3 ? 0 : (length + segment - 1) / segment;
    }

    public synchronized void close() {
        open = false;
        defaultAddress = null;
        mode = 0;
    }

    private void ensureOpen() throws IOException {
        if (!open) throw new IOException("SMS connection is closed");
    }
}
