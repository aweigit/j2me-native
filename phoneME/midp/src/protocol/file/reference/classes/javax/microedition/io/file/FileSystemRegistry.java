package javax.microedition.io.file;

import java.util.Enumeration;
import java.util.Vector;
import com.sun.j2me.security.AccessController;

public final class FileSystemRegistry {
    private static final Vector listeners = new Vector();

    private FileSystemRegistry() {}

    public static Enumeration listRoots() {
        AccessController.checkPermission("javax.microedition.io.Connector.file.read");
        Vector roots = new Vector(1);
        if (System.getProperty("fileconn.dir.memorycard") != null) {
            roots.addElement("E:/");
        }
        return roots.elements();
    }

    public static synchronized boolean addFileSystemListener(FileSystemListener listener) {
        if (listener == null) throw new NullPointerException();
        AccessController.checkPermission("javax.microedition.io.Connector.file.read");
        if (!listeners.contains(listener)) listeners.addElement(listener);
        return true;
    }

    public static synchronized boolean removeFileSystemListener(FileSystemListener listener) {
        if (listener == null) throw new NullPointerException();
        return listeners.removeElement(listener);
    }
}
