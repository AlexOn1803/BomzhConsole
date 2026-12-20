package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public class LayerManager {
  java.util.Vector l = new java.util.Vector(); int vx, vy, vw = 10000, vh = 10000;
  public void append(Layer x) { l.removeElement(x); l.addElement(x); }
  public void insert(Layer x, int i) { l.removeElement(x); l.insertElementAt(x, i); }
  public void remove(Layer x) { l.removeElement(x); }
  public Layer getLayerAt(int i) { return (Layer) l.elementAt(i); }
  public int getSize() { return l.size(); }
  public void setViewWindow(int x, int y, int w, int h) { vx = x; vy = y; vw = w; vh = h; }
  public void paint(Graphics g, int x, int y) {
    int cx = g.getClipX(), cy = g.getClipY(), cw = g.getClipWidth(), ch = g.getClipHeight();
    g.translate(x - vx, y - vy); g.clipRect(vx, vy, vw, vh);
    for (int i = l.size() - 1; i >= 0; i--) ((Layer) l.elementAt(i)).paint(g);
    g.translate(vx - x, vy - y); g.setClip(cx, cy, cw, ch);
  }
}
