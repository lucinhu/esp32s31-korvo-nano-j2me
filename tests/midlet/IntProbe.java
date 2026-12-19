import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Graphics;
import jitperf.JitPerf;

/** Run the same eight CPU kernels as the host, before any display work. */
public final class IntProbe extends MIDlet implements Runnable {
    public void startApp() {
        JitPerf.warm(0);
        final int n = 60000;
        long t = System.currentTimeMillis();
        result("locals", t, JitPerf.locals(n));
        t = System.currentTimeMillis();
        result("constants", t, JitPerf.constants(n));
        t = System.currentTimeMillis();
        result("fields", t, JitPerf.fields(n));
        t = System.currentTimeMillis();
        result("arrays", t, JitPerf.arrays(n));
        t = System.currentTimeMillis();
        result("mixed", t, JitPerf.mixed(n));
        t = System.currentTimeMillis();
        result("branches", t, JitPerf.branches(n));
        t = System.currentTimeMillis();
        result("bytes", t, JitPerf.bytes(n));
        t = System.currentTimeMillis();
        result("matrix", t, JitPerf.matrix(n));
        System.out.println("INT_DONE");
        Display.getDisplay(this).setCurrent(new Screen());
        new Thread(this).start();
    }

    public void run() {
        try { Thread.sleep(100); } catch (InterruptedException ignored) {}
        notifyDestroyed();
    }

    private static void result(String name, long start, int value) {
        long ms = System.currentTimeMillis() - start;
        System.out.println("INT_KERNEL name=" + name + " ms=" + ms + " crc=" + Integer.toHexString(value));
    }

    public void pauseApp() {}
    public void destroyApp(boolean unconditional) {}

    static final class Screen extends Canvas {
        protected void paint(Graphics g) {
            g.setColor(0);
            g.fillRect(0, 0, getWidth(), getHeight());
        }
    }
}
