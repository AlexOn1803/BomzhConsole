package javax.microedition.lcdui;
public class Graphics {
  public static final int HCENTER = 1, VCENTER = 2, LEFT = 4, RIGHT = 8, TOP = 16, BOTTOM = 32, BASELINE = 64, SOLID = 0, DOTTED = 1;
  final Image img;
  int tx, ty, cx, cy, cw, ch, color, stroke;
  Font font = Font.getDefaultFont();
  Graphics(Image i) { img = i; cw = i.w; ch = i.h; }
  public void translate(int x, int y) { tx += x; ty += y; }
  public int getTranslateX() { return tx; }
  public int getTranslateY() { return ty; }
  public int getColor() { return color; }
  public int getRedComponent() { return (color >> 16) & 0xff; }
  public int getGreenComponent() { return (color >> 8) & 0xff; }
  public int getBlueComponent() { return color & 0xff; }
  public int getGrayScale() { return (getRedComponent() * 30 + getGreenComponent() * 59 + getBlueComponent() * 11) / 100; }
  public void setColor(int r, int g, int b) { color = ((r & 0xff) << 16) | ((g & 0xff) << 8) | (b & 0xff); }
  public void setColor(int rgb) { color = rgb & 0xffffff; }
  public void setGrayScale(int v) { setColor(v, v, v); }
  public Font getFont() { return font; }
  public void setFont(Font f) { font = f == null ? Font.getDefaultFont() : f; }
  public int getStrokeStyle() { return stroke; }
  public void setStrokeStyle(int s) { stroke = s; }
  public int getClipX() { return cx - tx; }
  public int getClipY() { return cy - ty; }
  public int getClipWidth() { return cw; }
  public int getClipHeight() { return ch; }
  public void clipRect(int x, int y, int w, int h) {
    x += tx; y += ty;
    int x2 = Math.min(cx + cw, x + w), y2 = Math.min(cy + ch, y + h);
    cx = Math.max(cx, x); cy = Math.max(cy, y);
    cw = Math.max(0, x2 - cx); ch = Math.max(0, y2 - cy);
  }
  public void setClip(int x, int y, int w, int h) {
    x += tx; y += ty;
    int x2 = Math.min(img.w, x + w), y2 = Math.min(img.h, y + h);
    cx = Math.max(0, x); cy = Math.max(0, y);
    cw = Math.max(0, x2 - cx); ch = Math.max(0, y2 - cy);
  }
  // all natives take absolute coordinates and the clip
  static native void fillRect0(int img, int x, int y, int w, int h, int cx, int cy, int cw, int ch, int color);
  static native void drawLine0(int img, int x1, int y1, int x2, int y2, int cx, int cy, int cw, int ch, int color);
  static native void fillTri0(int img, int x1, int y1, int x2, int y2, int x3, int y3, int cx, int cy, int cw, int ch, int color);
  static native void arc0(int img, int x, int y, int w, int h, int sa, int aa, boolean fill, int cx, int cy, int cw, int ch, int color);
  static native void drawImage0(int dst, int src, int sx, int sy, int w, int h, int transform, int dx, int dy, int cx, int cy, int cw, int ch);
  static native void drawString0(int img, String s, int x, int y, int fontId, int cx, int cy, int cw, int ch, int color);
  static native void drawRGB0(int img, int[] rgb, int off, int scan, int x, int y, int w, int h, boolean alpha, int cx, int cy, int cw, int ch);
  public void fillRect(int x, int y, int w, int h) { if (w > 0 && h > 0) fillRect0(img.id, x + tx, y + ty, w, h, cx, cy, cw, ch, color); }
  public void drawRect(int x, int y, int w, int h) {
    if (w < 0 || h < 0) return;
    x += tx; y += ty;
    fillRect0(img.id, x, y, w + 1, 1, cx, cy, cw, ch, color); fillRect0(img.id, x, y + h, w + 1, 1, cx, cy, cw, ch, color);
    fillRect0(img.id, x, y, 1, h + 1, cx, cy, cw, ch, color); fillRect0(img.id, x + w, y, 1, h + 1, cx, cy, cw, ch, color);
  }
  public void clearRect(int x, int y, int w, int h) { fillRect(x, y, w, h); }
  public void drawLine(int x1, int y1, int x2, int y2) { drawLine0(img.id, x1 + tx, y1 + ty, x2 + tx, y2 + ty, cx, cy, cw, ch, color); }
  public void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3) { fillTri0(img.id, x1 + tx, y1 + ty, x2 + tx, y2 + ty, x3 + tx, y3 + ty, cx, cy, cw, ch, color); }
  public void drawArc(int x, int y, int w, int h, int sa, int aa) { arc0(img.id, x + tx, y + ty, w, h, sa, aa, false, cx, cy, cw, ch, color); }
  public void fillArc(int x, int y, int w, int h, int sa, int aa) { arc0(img.id, x + tx, y + ty, w, h, sa, aa, true, cx, cy, cw, ch, color); }
  public void drawRoundRect(int x, int y, int w, int h, int aw, int ah) {
    int rx = Math.min(aw / 2, w / 2), ry = Math.min(ah / 2, h / 2);
    drawLine(x + rx, y, x + w - rx, y); drawLine(x + rx, y + h, x + w - rx, y + h);
    drawLine(x, y + ry, x, y + h - ry); drawLine(x + w, y + ry, x + w, y + h - ry);
    drawArc(x, y, 2 * rx, 2 * ry, 90, 90); drawArc(x + w - 2 * rx, y, 2 * rx, 2 * ry, 0, 90);
    drawArc(x, y + h - 2 * ry, 2 * rx, 2 * ry, 180, 90); drawArc(x + w - 2 * rx, y + h - 2 * ry, 2 * rx, 2 * ry, 270, 90);
  }
  public void fillRoundRect(int x, int y, int w, int h, int aw, int ah) {
    int rx = Math.min(aw / 2, w / 2), ry = Math.min(ah / 2, h / 2);
    fillRect(x + rx, y, w - 2 * rx, h); fillRect(x, y + ry, rx, h - 2 * ry); fillRect(x + w - rx, y + ry, rx, h - 2 * ry);
    fillArc(x, y, 2 * rx, 2 * ry, 90, 90); fillArc(x + w - 2 * rx, y, 2 * rx, 2 * ry, 0, 90);
    fillArc(x, y + h - 2 * ry, 2 * rx, 2 * ry, 180, 90); fillArc(x + w - 2 * rx, y + h - 2 * ry, 2 * rx, 2 * ry, 270, 90);
  }
  private int ax(int x, int w, int anchor) { return (anchor & HCENTER) != 0 ? x - w / 2 : (anchor & RIGHT) != 0 ? x - w : x; }
  public void drawString(String s, int x, int y, int anchor) {
    if (s == null) throw new NullPointerException();
    int w = font.stringWidth(s);
    x = ax(x, w, anchor);
    if ((anchor & BOTTOM) != 0) y -= font.getHeight();
    else if ((anchor & BASELINE) != 0) y -= font.getBaselinePosition();
    else if ((anchor & VCENTER) != 0) y -= font.getHeight() / 2;
    drawString0(img.id, s, x + tx, y + ty, font.id(), cx, cy, cw, ch, color);
  }
  public void drawSubstring(String s, int o, int l, int x, int y, int a) { drawString(s.substring(o, o + l), x, y, a); }
  public void drawChar(char c, int x, int y, int a) { drawString(String.valueOf(c), x, y, a); }
  public void drawChars(char[] c, int o, int l, int x, int y, int a) { drawString(new String(c, o, l), x, y, a); }
  public void drawImage(Image i, int x, int y, int anchor) {
    if (i == null) throw new NullPointerException();
    x = ax(x, i.w, anchor);
    if ((anchor & BOTTOM) != 0) y -= i.h; else if ((anchor & VCENTER) != 0) y -= i.h / 2;
    drawImage0(img.id, i.id, 0, 0, i.w, i.h, 0, x + tx, y + ty, cx, cy, cw, ch);
  }
  public void drawRegion(Image src, int sx, int sy, int w, int h, int transform, int x, int y, int anchor) {
    if (src == null) throw new NullPointerException();
    boolean swap = (transform & 4) != 0;   // rotations by 90/270 swap width and height
    int dw = swap ? h : w, dh = swap ? w : h;
    x = ax(x, dw, anchor);
    if ((anchor & BOTTOM) != 0) y -= dh; else if ((anchor & VCENTER) != 0) y -= dh / 2;
    drawImage0(img.id, src.id, sx, sy, w, h, transform, x + tx, y + ty, cx, cy, cw, ch);
  }
  public void drawRGB(int[] rgb, int off, int scan, int x, int y, int w, int h, boolean alpha) { drawRGB0(img.id, rgb, off, scan, x + tx, y + ty, w, h, alpha, cx, cy, cw, ch); }
  public void copyArea(int sx, int sy, int w, int h, int dx, int dy, int anchor) {
    Image tmp = Image.createImage(w, h);
    drawImage0(tmp.id, img.id, sx + tx, sy + ty, w, h, 0, 0, 0, 0, 0, w, h);
    dx = ax(dx, w, anchor);
    drawImage0(img.id, tmp.id, 0, 0, w, h, 0, dx + tx, dy + ty, cx, cy, cw, ch);
  }
  public int getDisplayColor(int c) { return c; }
}
