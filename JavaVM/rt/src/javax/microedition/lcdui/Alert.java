package javax.microedition.lcdui;
public class Alert extends TextScreen {
  public static final int FOREVER = -2;
  public static final Command DISMISS_COMMAND = new Command("OK", Command.OK, 0);
  Displayable next; int timeout = 2000;
  public Alert(String t) { this(t, null, null, null); }
  public Alert(String t, String text, Image i, AlertType ty) { title = t; setString(text); }
  public void setString(String s) { lines.removeAllElements(); if (s != null) wrapInto(s); }
  public void setTimeout(int ms) { timeout = ms; }
  public int getTimeout() { return timeout; }
  public int getDefaultTimeout() { return 2000; }
  public void setImage(Image i) {}
  public void setType(AlertType t) {}
  boolean key0(int code, boolean down) {
    if (down && listener == null && next != null) { Display.getDisplay(null).setCurrent(next); return true; }
    return false;
  }
}
