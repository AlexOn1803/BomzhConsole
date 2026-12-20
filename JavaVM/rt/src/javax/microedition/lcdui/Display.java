package javax.microedition.lcdui;
import javax.microedition.midlet.MIDlet;
public class Display {
  public static final int LIST_ELEMENT = 1, CHOICE_GROUP_ELEMENT = 2, ALERT = 3, COLOR_BACKGROUND = 0, COLOR_FOREGROUND = 1, COLOR_HIGHLIGHTED_BACKGROUND = 2, COLOR_HIGHLIGHTED_FOREGROUND = 3, COLOR_BORDER = 4, COLOR_HIGHLIGHTED_BORDER = 5;
  private static Display inst;
  static final Object lock = new Object();             // painting and key callbacks never run at the same time
  static Displayable current;
  static boolean repaintPending;
  static final java.util.Vector serial = new java.util.Vector();
  static Image screen;                                 // what the display shows
  private Display() {}
  public static Display getDisplay(MIDlet m) { if (inst == null) inst = new Display(); return inst; }
  public Displayable getCurrent() { return current; }
  public void setCurrent(Displayable d) {
    synchronized (lock) {
      if (d == current) { repaintPending = true; lock.notifyAll(); return; }
      if (current != null) { current.shown = false; current.hideNotify0(); }
      current = d;
      if (d != null) { d.shown = true; d.showNotify0(); }
      repaintPending = true; lock.notifyAll();
    }
  }
  public void setCurrent(Alert a, Displayable next) { a.next = next; setCurrent(a); }
  public void setCurrentItem(Item i) {}
  public boolean isColor() { return true; }
  public int numColors() { return 65536; }
  public int numAlphaLevels() { return 256; }
  public boolean vibrate(int ms) { bz.Native.vibrate(ms); return true; }
  public boolean flashBacklight(int ms) { return true; }
  public int getColor(int which) { return which == COLOR_BACKGROUND || which == COLOR_HIGHLIGHTED_FOREGROUND ? 0xffffff : 0; }
  public void callSerially(Runnable r) { synchronized (lock) { serial.addElement(r); lock.notifyAll(); } }
  public int getBestImageWidth(int t) { return 0; }
  public int getBestImageHeight(int t) { return 0; }

  static void requestRepaint(Displayable d) { synchronized (lock) { if (d == current) { repaintPending = true; lock.notifyAll(); } } }
  static void serviceRepaints(Displayable d) { synchronized (lock) { if (repaintPending && d == current) paintNow(); } }
  static void paintNow() {
    repaintPending = false;
    Displayable d = current;
    if (d == null) return;
    if (d instanceof javax.microedition.lcdui.game.GameCanvas) return;   // GameCanvas paints with flushGraphics()
    Graphics g = screen.getGraphics();
    d.paint0(g);
    bz.Native.flush(screen.id);
  }
  static void flushGameCanvas(Image buffer) { synchronized (lock) { bz.Native.flush(buffer.id); } }

  public static void startEventLoop() {
    screen = Image.createImage(bz.Native.SCREEN_W, bz.Native.SCREEN_H);
    Thread t = new Thread(new Runnable() { public void run() { loop(); } }, "event");
    t.start();
  }
  private static void loop() {
    while (true) {
      int ev = bz.Native.waitEvent(repaintPending || serial.size() > 0 ? 0 : 20);
      synchronized (lock) {
        if (ev != 0) {
          int code = (short) (ev & 0xffff), kind = (ev >> 16) - 1;   // 0 pressed, 1 released, 2 repeated
          Displayable d = current;
          if (d instanceof Canvas) {
            if (d instanceof javax.microedition.lcdui.game.GameCanvas) ((javax.microedition.lcdui.game.GameCanvas) d).keyState(code, kind);
            try { ((Canvas) d).dispatchKey(code, kind); } catch (Throwable e) { e.printStackTrace(); }
          } else if (d != null) {
            if (!d.key0(code, kind == 0) && kind == 0) softKey(d, code);
          }
        }
        while (serial.size() > 0) {
          Runnable r = (Runnable) serial.elementAt(0); serial.removeElementAt(0);
          try { r.run(); } catch (Throwable e) { e.printStackTrace(); }
        }
        if (repaintPending) { try { paintNow(); } catch (Throwable e) { e.printStackTrace(); } }
      }
      Thread.yield();
    }
  }
  /** soft keys trigger commands: left soft = first command, right soft = second (or BACK/EXIT) */
  static void softKey(Displayable d, int code) {
    if (d.listener == null || d.commands.size() == 0) return;
    Command c = null;
    if (code == -6 || code == -5) c = (Command) d.commands.elementAt(0);
    else if (code == -7) c = (Command) d.commands.elementAt(d.commands.size() > 1 ? 1 : 0);
    if (c != null) d.listener.commandAction(c, d);
  }
}
