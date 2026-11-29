import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;
import javax.microedition.lcdui.game.Sprite;
import javax.microedition.midlet.MIDlet;

public final class Graphics2DBench extends MIDlet implements Runnable {
    private Image target, tile;
    private final int[] pixels = new int[240 * 320];

    protected void startApp() { new Thread(this).start(); }
    protected void pauseApp() {}
    protected void destroyApp(boolean unconditional) {}

    private int pixel(int x, int y) {
        target.getRGB(pixels, 0, 1, x, y, 1, 1);
        return pixels[0] & 0xffffff;
    }

    private void checkRegion(Graphics g) {
        Image source = Image.createImage(4, 3);
        Graphics paint = source.getGraphics();
        paint.setColor(0xff0000);
        paint.fillRect(0, 0, 4, 3);

        g.setColor(0);
        g.fillRect(0, 0, 16, 16);
        g.drawRegion(null, 0, 0, 4, 3, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, 0, 0, -1, 3, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, 0, 0, 4, 0, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, -1, 0, 4, 3, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, 1, 0, 4, 3, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, Integer.MAX_VALUE, 0, 4, 3, Sprite.TRANS_NONE, 2, 2, 0);
        g.drawRegion(source, 0, 0, 4, 3, 8, 2, 2, 0);
        g.drawRegion(source, 0, 0, 4, 3, Sprite.TRANS_NONE, 2, 2, Graphics.BASELINE);
        target.getRGB(pixels, 0, 16, 0, 0, 16, 16);
        for (int i = 0; i < 16 * 16; i++) {
            if ((pixels[i] & 0xffffff) != 0) {
                throw new RuntimeException("invalid drawRegion changed pixels");
            }
        }

        g.drawRegion(source, 0, 0, Integer.MAX_VALUE, 9, Sprite.TRANS_ROT90,
                     6, 8, Graphics.RIGHT | Graphics.BOTTOM);
        g.drawRegion(target, 3, 4, 1, 1, Sprite.TRANS_NONE, 1, 1, 0);
        target.getRGB(pixels, 0, 16, 0, 0, 16, 16);
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                int expected = x >= 3 && x < 6 && y >= 4 && y < 8 ? 0xff0000 : 0;
                if ((pixels[y * 16 + x] & 0xffffff) != expected) {
                    throw new RuntimeException("capped drawRegion bounds or anchor");
                }
            }
        }
        System.out.println("DRAW_REGION_COMPAT_OK");
    }

    private void checkCopy(Graphics g, int sx, int sy, int dx, int dy) {
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                g.setColor((y << 20) | (x << 12) | ((x + y) << 3));
                g.fillRect(x, y, 1, 1);
            }
        }
        int[] before = new int[16 * 16];
        target.getRGB(before, 0, 16, 0, 0, 16, 16);
        g.setClip(3, 3, 9, 9);
        g.copyArea(sx, sy, 8, 8, dx, dy, Graphics.TOP | Graphics.LEFT);
        target.getRGB(pixels, 0, 16, 0, 0, 16, 16);
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                int ix = x, iy = y;
                if (x >= 3 && x < 12 && y >= 3 && y < 12 &&
                    x >= dx && x < dx + 8 && y >= dy && y < dy + 8) {
                    ix = x - dx + sx;
                    iy = y - dy + sy;
                }
                if (pixels[y * 16 + x] != before[iy * 16 + ix])
                    throw new RuntimeException("overlapping clipped copyArea");
            }
        }
        g.setClip(0, 0, 240, 320);
    }

    private void checkDrawRGBAlpha(Graphics g) {
        int[] alpha = {0, 31, 64, 128, 192, 251, 252, 255};
        int[] blue = new int[alpha.length];
        for (int i = 0; i < alpha.length; i++) {
            blue[i] = (alpha[i] << 24) | 0xff;
        }
        g.setColor(0xff0000);
        g.fillRect(0, 0, alpha.length, 3);
        g.setColor(0);
        g.fillRect(0, 0, alpha.length, 1);
        g.drawRGB(blue, 0, blue.length, 0, 0, blue.length, 1, true);
        g.drawRGB(blue, 0, blue.length, 0, 1, blue.length, 1, true);
        g.drawRGB(blue, 0, blue.length, 0, 2, blue.length, 1, false);
        for (int i = 0; i < alpha.length; i++) {
            int expectedBlue = alpha[i] & 0xf8;
            int expectedRed = ((255 - alpha[i]) & 0xf8) << 16;
            if ((pixel(i, 0) & 0xf8fcf8) != expectedBlue ||
                (pixel(i, 1) & 0xf8fcf8) != (expectedRed | expectedBlue) ||
                pixel(i, 2) != 0xff) {
                throw new RuntimeException("drawRGB alpha " + alpha[i]);
            }
        }
        System.out.println("DRAW_RGB_ALPHA_OK");
    }

    private void bench(Graphics g, int kind) {
        int count = 30000;
        g.setClip(4, 4, 226, 300);
        long start = System.currentTimeMillis();
        for (int i = 0; i < count; i++) {
            int x = i % 160, y = (i * 13) % 280;
            if (kind == 0) {
                g.drawRegion(tile, 2, 3, 64, 32, Sprite.TRANS_NONE, x, y, Graphics.TOP | Graphics.LEFT);
            } else if (kind == 1) {
                g.copyArea(12, 12, 64, 32, 24, 26, Graphics.TOP | Graphics.LEFT);
                g.copyArea(24, 26, 64, 32, 12, 12, Graphics.TOP | Graphics.LEFT);
            } else if (kind == 2) {
                g.drawLine(x + 80, y, x - 10, y);
                g.drawLine(x, y + 24, x, y - 10);
                int dx = (i & 1) == 0 ? 60 : -60;
                int dy = (i & 2) == 0 ? 27 : -27;
                if ((i & 4) == 0) g.drawLine(x, y, x + dx, y + dy);
                else g.drawLine(x, y, x + dy, y + dx);
            } else {
                g.drawString("都市 123 ABC", x, y, Graphics.TOP | Graphics.LEFT);
            }
        }
        long elapsed = System.currentTimeMillis() - start;
        target.getRGB(pixels, 0, 240, 0, 0, 240, 320);
        int checksum = 0;
        for (int i = 0; i < pixels.length; i++) checksum = checksum * 31 + pixels[i];
        System.out.println("GRAPHICS_2D kind=" + kind + " ms=" + elapsed + " checksum=" + checksum);
    }

    public void run() {
        try {
            target = Image.createImage(240, 320);
            tile = Image.createImage(72, 40);
            Graphics tg = tile.getGraphics();
            tg.setColor(0x003399);
            tg.fillRect(0, 0, 72, 40);
            tg.setColor(0xffa600);
            tg.fillRect(9, 10, 40, 15);
            Graphics g = target.getGraphics();
            checkRegion(g);
            checkDrawRGBAlpha(g);
            checkCopy(g, 2, 2, 5, 4);
            checkCopy(g, 5, 4, 2, 2);
            checkCopy(g, 2, 3, 5, 3);
            g.setColor(0);
            g.fillRect(0, 0, 240, 320);
            g.setClip(3, 3, 8, 8);
            g.setColor(0xffffff);
            g.drawLine(20, 3, -10, 3);
            g.drawLine(3, 20, 3, -10);
            if (pixel(3, 3) != 0xffffff || pixel(10, 3) != 0xffffff ||
                pixel(3, 10) != 0xffffff || pixel(11, 3) != 0 ||
                pixel(3, 11) != 0 || pixel(2, 3) != 0)
                throw new RuntimeException("solid line endpoints or clip");
            g.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD | Font.STYLE_UNDERLINED, Font.SIZE_MEDIUM));
            for (int kind = 0; kind < 4; kind++) bench(g, kind);
            System.out.println("GRAPHICS_2D_OK");

            // Exercise a full repaint followed by a partial repaint.
            Canvas canvas = new Canvas() {
                protected void paint(Graphics frame) { frame.drawImage(target, 0, 0, 0); }
            };
            canvas.setFullScreenMode(true);
            Display.getDisplay(this).setCurrent(canvas);
            Thread.sleep(100);
            g.setClip(0, 0, 240, 320);
            g.setColor(0xff0000);
            g.fillRect(10, 10, 31, 25);
            canvas.repaint(10, 10, 31, 25);
            canvas.serviceRepaints();
            Thread.sleep(400);
        } catch (Throwable t) {
            t.printStackTrace();
            System.out.println("GRAPHICS_2D_FAILED " + t);
        } finally {
            notifyDestroyed();
        }
    }
}
