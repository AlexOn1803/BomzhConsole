package javax.microedition.midlet;
import javax.microedition.lcdui.Display;
public abstract class MIDlet {
  protected MIDlet() {}
  protected abstract void startApp() throws MIDletStateChangeException;
  protected abstract void pauseApp();
  protected abstract void destroyApp(boolean unconditional) throws MIDletStateChangeException;
  public final void notifyDestroyed() { bz.Native.exit(); }
  public final void notifyPaused() {}
  public final void resumeRequest() {}
  public final String getAppProperty(String key) { return bz.Native.appProperty(key); }
  public final boolean platformRequest(String url) { return false; }
  public final int checkPermission(String p) { return 1; }
  /** Called by the VM: creates the MIDlet, starts the event loop and the application. */
  static void boot(String className) throws Throwable {
    final MIDlet m = (MIDlet) Class.forName(className).newInstance();
    Display.startEventLoop();
    m.startApp();
  }
}
