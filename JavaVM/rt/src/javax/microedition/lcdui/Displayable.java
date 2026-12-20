package javax.microedition.lcdui;
public abstract class Displayable {
  String title; Ticker ticker; CommandListener listener; java.util.Vector commands = new java.util.Vector();
  boolean shown;
  public int getWidth() { return bz.Native.SCREEN_W; }
  public int getHeight() { return bz.Native.SCREEN_H; }
  public boolean isShown() { return shown; }
  public void addCommand(Command c) { if (!commands.contains(c)) commands.addElement(c); }
  public void removeCommand(Command c) { commands.removeElement(c); }
  public void setCommandListener(CommandListener l) { listener = l; }
  public String getTitle() { return title; }
  public void setTitle(String t) { title = t; }
  public Ticker getTicker() { return ticker; }
  public void setTicker(Ticker t) { ticker = t; }
  protected void sizeChanged(int w, int h) {}
  void showNotify0() {}
  void hideNotify0() {}
  void paint0(Graphics g) {}            // screens that are not Canvas draw themselves here
  boolean key0(int code, boolean down) { return false; }
}
