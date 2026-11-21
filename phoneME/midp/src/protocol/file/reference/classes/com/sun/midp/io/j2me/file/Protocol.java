package com.sun.midp.io.j2me.file;

import com.sun.cldc.io.ConnectionBaseInterface;
import com.sun.j2me.security.AccessController;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.UnsupportedEncodingException;
import java.util.Enumeration;
import java.util.Vector;
import javax.microedition.io.Connection;
import javax.microedition.io.Connector;
import javax.microedition.io.file.ConnectionClosedException;
import javax.microedition.io.file.FileConnection;
import javax.microedition.io.file.IllegalModeException;

public final class Protocol implements ConnectionBaseInterface, FileConnection {
    private static final String ROOT_PATH = "/E:/";
    private static final String READ_PERMISSION = "javax.microedition.io.Connector.file.read";
    private static final String WRITE_PERMISSION = "javax.microedition.io.Connector.file.write";
    private static final int EXISTS = 1, DIRECTORY = 2, READABLE = 4, WRITABLE = 8, HIDDEN = 16;
    private static final int FLAGS = 0, FILE_SIZE = 1, MODIFIED = 2, DIR_SIZE = 3,
        TREE_SIZE = 4, TOTAL = 5, AVAILABLE = 6, USED = 7;
    private static final int CREATE = 0, MKDIR = 1, DELETE = 2, RENAME = 3,
        TRUNCATE = 4, SET_READABLE = 5, SET_WRITABLE = 6, SET_HIDDEN = 7;

    private String path;
    private byte[] nativePath;
    private boolean directoryHint;
    private int mode;
    private boolean open;
    private FileInput input;
    private FileOutput output;

    public synchronized Connection openPrim(String name, int mode, boolean timeouts)
            throws IOException {
        if (nativePath != null) throw new IOException("File connection already initialized");
        if (mode != Connector.READ && mode != Connector.WRITE && mode != Connector.READ_WRITE) {
            throw new IllegalArgumentException("Invalid file access mode");
        }
        String relative = parseUrl(name);
        this.mode = mode;
        checkPermissions(name);
        setPath(relative, name.endsWith("/"));
        // A connection can refer to a file that has yet to be created.
        query0(nativePath, FLAGS);
        open = true;
        return this;
    }

    private void checkPermissions(String resource) {
        if (mode != Connector.WRITE) AccessController.checkPermission(READ_PERMISSION, resource);
        if (mode != Connector.READ) AccessController.checkPermission(WRITE_PERMISSION, resource);
    }

    private static String parseUrl(String name) {
        if (name.startsWith("///")) {
            name = name.substring(3);
        } else if (name.toLowerCase().startsWith("//localhost/")) {
            name = name.substring(12);
        } else {
            throw new IllegalArgumentException("Expected a local file URL");
        }
        if (name.length() == 2 && name.equalsIgnoreCase("E:")) return "";
        if (name.length() < 3 || !name.substring(0, 3).equalsIgnoreCase("E:/")) {
            throw new IllegalArgumentException("Unknown file root");
        }
        StringBuffer path = new StringBuffer();
        int start = 3;
        while (start < name.length()) {
            int end = name.indexOf('/', start);
            if (end < 0) end = name.length();
            String part = decode(name.substring(start, end));
            validateName(part);
            if (path.length() != 0) path.append('/');
            path.append(part);
            start = end + 1;
        }
        return path.toString();
    }

    private static byte[] utf8(String value) {
        try {
            return value.getBytes("UTF-8");
        } catch (UnsupportedEncodingException impossible) {
            throw new RuntimeException(impossible.toString());
        }
    }

    private static String utf8(byte[] bytes, int start, int length) {
        try {
            return new String(bytes, start, length, "UTF-8");
        } catch (UnsupportedEncodingException impossible) {
            throw new RuntimeException(impossible.toString());
        }
    }

    private static String decode(String part) {
        if (part.indexOf('%') < 0) return part;
        byte[] bytes = utf8(part);
        int length = 0;
        for (int i = 0; i < bytes.length; i++) {
            int value = bytes[i];
            if (value == '%') {
                if (i + 2 >= bytes.length) throw new IllegalArgumentException("Invalid URL escape");
                int hi = Character.digit((char)bytes[++i], 16);
                int lo = Character.digit((char)bytes[++i], 16);
                if (hi < 0 || lo < 0) throw new IllegalArgumentException("Invalid URL escape");
                value = hi * 16 + lo;
            }
            bytes[length++] = (byte)value;
        }
        return utf8(bytes, 0, length);
    }

    private static String escape(String value) {
        byte[] bytes = utf8(value);
        String hex = "0123456789ABCDEF";
        StringBuffer url = new StringBuffer(value.length());
        for (int i = 0; i < bytes.length; i++) {
            int b = bytes[i] & 255;
            if (b >= 'a' && b <= 'z' || b >= 'A' && b <= 'Z' ||
                    b >= '0' && b <= '9' || "-._~/".indexOf(b) >= 0) {
                url.append((char)b);
            } else {
                url.append('%').append(hex.charAt(b >> 4)).append(hex.charAt(b & 15));
            }
        }
        return url.toString();
    }

    private static void validateName(String name) {
        if (name.length() == 0 || name.equals(".") || name.equals("..") ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 ||
                name.indexOf(':') >= 0 || name.indexOf(0) >= 0) {
            throw new IllegalArgumentException("Invalid file name");
        }
    }

    private void setPath(String relative, boolean hint) {
        byte[] bytes = utf8(relative);
        path = relative;
        nativePath = bytes;
        directoryHint = hint || relative.length() == 0;
    }

    private void checkOpen() {
        if (!open) throw new ConnectionClosedException();
    }

    private void requireRead() {
        checkOpen();
        if (mode == Connector.WRITE) throw new IllegalModeException();
    }

    private void requireWrite() {
        checkOpen();
        if (mode == Connector.READ) throw new IllegalModeException();
    }

    private long metadata(int field, long onError) {
        requireRead();
        try {
            return query0(nativePath, field);
        } catch (IOException failure) {
            return onError;
        }
    }

    private boolean isFlagSet(int flag) {
        return (metadata(FLAGS, 0) & flag) != 0;
    }

    public synchronized boolean isOpen() { return open; }
    public synchronized boolean exists() { return isFlagSet(EXISTS); }
    public synchronized boolean isDirectory() { return isFlagSet(DIRECTORY); }
    public synchronized boolean canRead() { return isFlagSet(READABLE); }
    public synchronized boolean canWrite() { return isFlagSet(WRITABLE); }
    public synchronized boolean isHidden() { return isFlagSet(HIDDEN); }
    public synchronized long lastModified() { return metadata(MODIFIED, 0); }
    public synchronized long totalSize() { return metadata(TOTAL, -1); }
    public synchronized long availableSize() { return metadata(AVAILABLE, -1); }
    public synchronized long usedSize() { return metadata(USED, -1); }

    public synchronized long fileSize() throws IOException {
        requireRead();
        return query0(nativePath, FILE_SIZE);
    }

    public synchronized long directorySize(boolean includeSubDirs) throws IOException {
        requireRead();
        return query0(nativePath, includeSubDirs ? TREE_SIZE : DIR_SIZE);
    }

    public synchronized String getPath() {
        return ROOT_PATH + path.substring(0, path.lastIndexOf('/') + 1);
    }

    private boolean directorySuffix() {
        if (open) {
            try {
                long flags = query0(nativePath, FLAGS);
                if ((flags & EXISTS) != 0) return (flags & DIRECTORY) != 0;
            } catch (IOException ignored) {}
        }
        return directoryHint;
    }

    public synchronized String getName() {
        if (path.length() == 0) return "";
        return path.substring(path.lastIndexOf('/') + 1) + (directorySuffix() ? "/" : "");
    }

    public synchronized String getURL() {
        return "file://" + ROOT_PATH + escape(path) +
                (path.length() != 0 && directorySuffix() ? "/" : "");
    }

    public Enumeration list() throws IOException {
        return list("*", false);
    }

    public synchronized Enumeration list(String filter, boolean includeHidden) throws IOException {
        requireRead();
        if (filter == null) throw new NullPointerException();
        if (filter.indexOf('/') >= 0 || filter.indexOf('\\') >= 0 || filter.indexOf(0) >= 0) {
            throw new IllegalArgumentException("Invalid list filter");
        }
        Vector entries = new Vector();
        byte[] list = list0(nativePath, includeHidden);
        for (int i = 0, start = 0; i < list.length; i++) {
            if (list[i] != 0) continue;
            String entry = utf8(list, start, i - start);
            int length = entry.length() - (entry.endsWith("/") ? 1 : 0);
            if (matches(filter, entry, length)) entries.addElement(entry);
            start = i + 1;
        }
        return entries.elements();
    }

    private static boolean matches(String filter, String name, int length) {
        int i = 0, j = 0, star = -1, retry = 0;
        while (j < length) {
            if (i < filter.length() && filter.charAt(i) == '*') {
                star = i++;
                retry = j;
            } else if (i < filter.length() && filter.charAt(i) == name.charAt(j)) {
                i++;
                j++;
            } else if (star != -1) {
                i = star + 1;
                j = ++retry;
            } else {
                return false;
            }
        }
        while (i < filter.length() && filter.charAt(i) == '*') i++;
        return i == filter.length();
    }

    public synchronized void create() throws IOException {
        requireWrite();
        if (directoryHint) throw new IOException("Use mkdir for a directory");
        change0(nativePath, CREATE, null, 0);
        directoryHint = false;
    }

    public synchronized void mkdir() throws IOException {
        requireWrite();
        change0(nativePath, MKDIR, null, 0);
        directoryHint = true;
    }

    private void closeStreams() throws IOException {
        try {
            if (output != null) output.close();
        } finally {
            if (input != null) input.close();
        }
    }

    public synchronized void delete() throws IOException {
        requireWrite();
        closeStreams();
        change0(nativePath, DELETE, null, 0);
    }

    public synchronized void rename(String newName) throws IOException {
        requireWrite();
        validateName(newName);
        boolean dir = directorySuffix();
        String target = path.substring(0, path.lastIndexOf('/') + 1) + newName;
        checkPermissions("file://" + ROOT_PATH + escape(target));
        closeStreams();
        change0(nativePath, RENAME, utf8(newName), 0);
        setPath(target, dir);
    }

    public synchronized void truncate(long byteOffset) throws IOException {
        requireWrite();
        if (byteOffset < 0) throw new IllegalArgumentException("Negative file offset");
        if (output != null) output.flush();
        change0(nativePath, TRUNCATE, null, byteOffset);
        if (output != null) position0(output.fd, Long.MAX_VALUE, 2);
    }

    public synchronized void setReadable(boolean readable) throws IOException {
        requireWrite();
        change0(nativePath, SET_READABLE, null, readable ? 1 : 0);
    }

    public synchronized void setWritable(boolean writable) throws IOException {
        requireWrite();
        change0(nativePath, SET_WRITABLE, null, writable ? 1 : 0);
    }

    public synchronized void setHidden(boolean hidden) throws IOException {
        requireWrite();
        change0(nativePath, SET_HIDDEN, null, hidden ? 1 : 0);
    }

    public synchronized void setFileConnection(String newName) throws IOException {
        checkOpen();
        if ((query0(nativePath, FLAGS) & DIRECTORY) == 0) throw new IOException("Not a directory");
        String target;
        if (newName.equals("..")) {
            if (path.length() == 0) throw new IOException("Already at the SD card root");
            int slash = path.lastIndexOf('/');
            target = slash < 0 ? "" : path.substring(0, slash);
        } else {
            if (newName.endsWith("/")) newName = newName.substring(0, newName.length() - 1);
            validateName(newName);
            target = path.length() == 0 ? newName : path + "/" + newName;
        }
        checkPermissions("file://" + ROOT_PATH + escape(target));
        long flags = query0(utf8(target), FLAGS);
        if ((flags & EXISTS) == 0) throw new IllegalArgumentException("File does not exist");
        closeStreams();
        setPath(target, (flags & DIRECTORY) != 0);
    }

    public synchronized InputStream openInputStream() throws IOException {
        requireRead();
        AccessController.checkPermission(READ_PERMISSION, getURL());
        if (input != null) throw new IOException("File input stream already open");
        input = new FileInput();
        try {
            input.fd = open0(nativePath, false, 0);
            return input;
        } catch (IOException failure) {
            input = null;
            throw failure;
        }
    }

    public DataInputStream openDataInputStream() throws IOException {
        return new DataInputStream(openInputStream());
    }

    public OutputStream openOutputStream() throws IOException {
        return openOutputStream(0);
    }

    public synchronized OutputStream openOutputStream(long byteOffset) throws IOException {
        requireWrite();
        if (byteOffset < 0) throw new IllegalArgumentException("Negative file offset");
        AccessController.checkPermission(WRITE_PERMISSION, getURL());
        if (output != null) throw new IOException("File output stream already open");
        output = new FileOutput();
        try {
            output.fd = open0(nativePath, true, byteOffset);
            return output;
        } catch (IOException failure) {
            output = null;
            throw failure;
        }
    }

    public DataOutputStream openDataOutputStream() throws IOException {
        return new DataOutputStream(openOutputStream());
    }

    public synchronized void close() {
        // Connector.openInputStream/openOutputStream close the connection after
        // obtaining a stream. The stream continues to own its descriptor.
        open = false;
    }

    private static void checkRange(byte[] data, int offset, int length) {
        if (offset < 0 || length < 0 || offset > data.length - length) {
            throw new IndexOutOfBoundsException();
        }
    }

    private static void checkStream(int fd) throws IOException {
        if (fd < 0) throw new IOException("File stream closed");
    }

    private final class FileInput extends InputStream {
        private int fd = -1;
        private final byte[] single = new byte[1];

        public int read() throws IOException {
            synchronized (Protocol.this) {
                return read(single, 0, 1) < 0 ? -1 : single[0] & 255;
            }
        }

        public int read(byte[] data, int offset, int length) throws IOException {
            synchronized (Protocol.this) {
                checkStream(fd);
                checkRange(data, offset, length);
                return length == 0 ? 0 : read0(fd, data, offset, length);
            }
        }

        public long skip(long amount) throws IOException {
            synchronized (Protocol.this) {
                checkStream(fd);
                return amount <= 0 ? 0 : position0(fd, amount, 1);
            }
        }

        public int available() throws IOException {
            synchronized (Protocol.this) {
                checkStream(fd);
                return (int)Math.min(Integer.MAX_VALUE, position0(fd, 0, 0));
            }
        }

        public void close() throws IOException {
            synchronized (Protocol.this) {
                if (fd < 0) return;
                int old = fd;
                fd = -1;
                input = null;
                close0(old);
            }
        }
    }

    private final class FileOutput extends OutputStream {
        private int fd = -1;
        private final byte[] single = new byte[1];

        public void write(int value) throws IOException {
            synchronized (Protocol.this) {
                single[0] = (byte)value;
                write(single, 0, 1);
            }
        }

        public void write(byte[] data, int offset, int length) throws IOException {
            synchronized (Protocol.this) {
                checkStream(fd);
                checkRange(data, offset, length);
                if (length != 0) write0(fd, data, offset, length);
            }
        }

        public void flush() throws IOException {
            synchronized (Protocol.this) {
                checkStream(fd);
                flush0(fd);
            }
        }

        public void close() throws IOException {
            synchronized (Protocol.this) {
                if (fd < 0) return;
                int old = fd;
                fd = -1;
                output = null;
                try {
                    flush0(old);
                } finally {
                    close0(old);
                }
            }
        }
    }

    private static native long query0(byte[] path, int field) throws IOException;
    private static native byte[] list0(byte[] path, boolean includeHidden) throws IOException;
    private static native void change0(byte[] path, int op, byte[] name, long argument) throws IOException;
    private static native int open0(byte[] path, boolean write, long offset) throws IOException;
    private static native int read0(int fd, byte[] bytes, int offset, int length) throws IOException;
    private static native void write0(int fd, byte[] bytes, int offset, int length) throws IOException;
    private static native long position0(int fd, long amount, int op) throws IOException;
    private static native void flush0(int fd) throws IOException;
    private static native void close0(int fd) throws IOException;
}
