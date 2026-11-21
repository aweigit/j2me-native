import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Enumeration;
import javax.microedition.io.Connector;
import javax.microedition.io.file.ConnectionClosedException;
import javax.microedition.io.file.FileConnection;
import javax.microedition.io.file.FileSystemRegistry;
import javax.microedition.io.file.IllegalModeException;
import javax.microedition.midlet.MIDlet;

public final class FileConnectionSmoke extends MIDlet {
    protected void startApp() {
        try {
            test();
            System.out.println("FILE_CONNECTION_SMOKE_OK");
        } catch (Throwable error) {
            System.out.println("FILE_CONNECTION_SMOKE_FAILED " + error);
            error.printStackTrace();
        } finally {
            notifyDestroyed();
        }
    }

    protected void pauseApp() {}
    protected void destroyApp(boolean unconditional) {}

    private static void require(boolean passed, String step) {
        if (!passed) throw new RuntimeException(step);
    }

    private static FileConnection open(String url) throws IOException {
        return (FileConnection)Connector.open(url, Connector.READ_WRITE);
    }

    private static void rejects(String url) throws IOException {
        try {
            FileConnection file = open(url);
            file.close();
            throw new RuntimeException("Accepted invalid URL " + url);
        } catch (IllegalArgumentException expected) {}
    }

    private static void test() throws IOException {
        final String rootUrl = "file:///E:/";
        require(rootUrl.equals(System.getProperty("fileconn.dir.memorycard")), "SD card property");
        require("1.0".equals(System.getProperty("microedition.io.file.FileConnection.version")), "API version");
        Enumeration roots = FileSystemRegistry.listRoots();
        require(roots.hasMoreElements() && "E:/".equals(roots.nextElement()) && !roots.hasMoreElements(), "roots");
        rejects(rootUrl + "%2e%2e/launcher.ini");
        rejects(rootUrl + "sub%2fother");
        rejects("file://another-host/E:/");
        rejects("file:///C:/");
        FileConnection root = (FileConnection)Connector.open(rootUrl, Connector.READ);
        try {
            require(root.exists() && root.isDirectory(), "root directory");
            require(root.totalSize() >= root.availableSize() && root.availableSize() >= 0, "capacity");
            try {
                root.mkdir();
                throw new RuntimeException("Directory creation accepted on READ connection");
            } catch (IllegalModeException expected) {}
        } finally {
            root.close();
        }
        try {
            root.list();
            throw new RuntimeException("Listing accepted on closed connection");
        } catch (ConnectionClosedException expected) {}

        String folderName = "phoneme-file-test-" + System.currentTimeMillis();
        String folderUrl = rootUrl + folderName + "/";
        FileConnection folder = open(folderUrl);
        boolean created = false;
        try {
            folder.mkdir();
            created = true;
            exerciseFolder(folder, folderUrl, folderName);
        } finally {
            try {
                if (created) folder.delete();
            } finally {
                folder.close();
            }
        }
    }

    private static void exerciseFolder(FileConnection folder, String url, String folderName) throws IOException {
        String name = "\u6D4B\u8BD5 file.txt";
        String renamed = "\u9605\u8BFB.txt";
        String entryUrl = url + "%E6%B5%8B%E8%AF%95%20file.txt";
        FileConnection file = open(entryUrl);
        boolean created = false;
        try {
            require(!file.exists() && file.fileSize() == -1, "initially absent");
            file.create();
            created = true;
            OutputStream output = Connector.openOutputStream(entryUrl);
            try {
                output.write(new byte[] {1, 2, 3, 4});
            } finally {
                output.close();
            }
            output = file.openOutputStream(2);
            try {
                output.write(8);
            } finally {
                output.close();
            }
            require(file.fileSize() == 4 && folder.directorySize(true) == 4, "overwrite and sizes");
            Enumeration files = folder.list("*.txt", false);
            require(files.hasMoreElements() && name.equals(files.nextElement()), "Unicode directory listing");
            require(file.getURL().equals(entryUrl), "escaped URL");
            InputStream input = Connector.openInputStream(file.getURL());
            try {
                require(input.read() == 1 && input.skip(1) == 1 && input.read() == 8, "read and skip");
            } finally {
                input.close();
            }

            file.rename(renamed);
            require(renamed.equals(file.getName()) && file.exists(), "rename updates connection");
            output = file.openOutputStream(999L);
            try {
                output.write(7);
                require(file.fileSize() == 5, "append past EOF");
                file.truncate(2L);
                output.write(9);
            } finally {
                output.close();
            }
            require(file.fileSize() == 3, "truncate moves file position");
            FileConnection browse = (FileConnection)Connector.open(url, Connector.READ);
            try {
                browse.setFileConnection(renamed);
                require(browse.getPath().equals("/E:/" + folderName + "/"), "file parent path");
                input = browse.openInputStream();
                try {
                    require(input.skip(2) == 2 && input.read() == 9 && input.read() < 0, "renamed file data");
                } finally {
                    input.close();
                }
            } finally {
                browse.close();
            }
        } finally {
            try {
                if (created) file.delete();
            } finally {
                file.close();
            }
        }
    }
}
