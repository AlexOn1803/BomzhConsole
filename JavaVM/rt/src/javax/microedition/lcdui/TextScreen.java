package javax.microedition.lcdui;
// shared drawing for Alert/Form/List/TextBox: title bar, lines of text, soft key labels
abstract class TextScreen extends Screen {
  java.util.Vector lines = new java.util.Vector();
  int sel = -1, top;
  void paint0(Graphics g) {
    Font f = Font.getFont(0, 0, Font.SIZE_MEDIUM), fb = Font.getFont(0, Font.STYLE_BOLD, Font.SIZE_MEDIUM);
    int W = getWidth(), H = getHeight(), lh = f.getHeight() + 4;
    g.setClip(0, 0, W, H);
    g.setColor(0x10141c); g.fillRect(0, 0, W, H);
    g.setColor(0x2a3444); g.fillRect(0, 0, W, lh + 6);
    g.setColor(0xffb21a); g.setFont(fb); g.drawString(title == null ? "" : title, 6, 4, Graphics.TOP | Graphics.LEFT);
    g.setFont(f);
    int y = lh + 12, vis = (H - y - lh - 8) / lh;
    if (sel >= 0) { if (sel < top) top = sel; if (sel >= top + vis) top = sel - vis + 1; }
    for (int i = top; i < lines.size() && i < top + vis; i++, y += lh) {
      if (i == sel) { g.setColor(0xffb21a); g.fillRect(2, y - 2, W - 4, lh); g.setColor(0x1a1200); } else g.setColor(0xe8eaee);
      g.drawString((String) lines.elementAt(i), 8, y, Graphics.TOP | Graphics.LEFT);
    }
    g.setColor(0x2a3444); g.fillRect(0, H - lh - 4, W, lh + 4);
    g.setColor(0xe8eaee);
    if (commands.size() > 0) g.drawString(((Command) commands.elementAt(0)).getLabel(), 6, H - lh, Graphics.TOP | Graphics.LEFT);
    if (commands.size() > 1) g.drawString(((Command) commands.elementAt(1)).getLabel(), W - 6, H - lh, Graphics.TOP | Graphics.RIGHT);
  }
  void wrapInto(String s) {
    Font f = Font.getFont(0, 0, Font.SIZE_MEDIUM);
    int W = getWidth() - 16;
    while (s.length() > 0) {
      int n = s.length();
      while (n > 1 && f.stringWidth(s.substring(0, n)) > W) { int sp = s.lastIndexOf(' ', n - 1); n = sp > 0 ? sp : n - 1; }
      lines.addElement(s.substring(0, n)); s = s.substring(n).trim();
    }
  }
  boolean key0(int code, boolean down) {
    if (!down || sel < 0) return false;
    if (code == -1 && sel > 0) { sel--; Display.requestRepaint(this); return true; }
    if (code == -2 && sel < lines.size() - 1) { sel++; Display.requestRepaint(this); return true; }
    return false;
  }
}
