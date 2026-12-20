package com.nokia.mid.ui;
import javax.microedition.lcdui.*;
public class DirectUtils {
  public static DirectGraphics getDirectGraphics(Graphics g) { return new DG(g); }
  public static Image createImage(int w, int h, int argb) {
    int[] p = new int[w * h]; for (int i = 0; i < p.length; i++) p[i] = argb;
    if ((argb >>> 24) == 0xff) { Image im = Image.createImage(w, h); Graphics g = im.getGraphics(); g.setColor(argb); g.fillRect(0, 0, w, h); return im; }
    return MutableAlpha.make(p, w, h);
  }
  public static Image createImage(byte[] d, int o, int l) { return Image.createImage(d, o, l); }
  static final class DG implements DirectGraphics {
    final Graphics g; int alpha = 0xff;
    DG(Graphics x) { g = x; }
    public void setARGBColor(int c) { alpha = c >>> 24; g.setColor(c & 0xffffff); }
    public void drawImage(Image i, int x, int y, int anchor, int m) {
      int t = 0;   // map Nokia flip/rotate to MIDP2 Sprite transforms
      boolean fh = (m & FLIP_HORIZONTAL) != 0, fv = (m & FLIP_VERTICAL) != 0; int rot = (m & 0x0fff) % 360;
      if (fh && fv) { fh = fv = false; rot = (rot + 180) % 360; }
      if (fv) { fh = true; rot = (rot + 180) % 360; }
      // Nokia rotations are counter-clockwise; Sprite ones are clockwise
      int cw = (360 - rot) % 360;
      if (!fh) t = cw == 0 ? 0 : cw == 90 ? 5 : cw == 180 ? 3 : 6;
      else t = cw == 0 ? 2 : cw == 90 ? 4 : cw == 180 ? 1 : 7;   // mirror first, then rotate
      g.drawRegion(i, 0, 0, i.getWidth(), i.getHeight(), t, x, y, anchor == 0 ? Graphics.TOP | Graphics.LEFT : anchor);
    }
    public void drawTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int c) { setARGBColor(c); g.drawLine(x1, y1, x2, y2); g.drawLine(x2, y2, x3, y3); g.drawLine(x3, y3, x1, y1); }
    public void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int c) { setARGBColor(c); g.fillTriangle(x1, y1, x2, y2, x3, y3); }
    public void drawPolygon(int[] xs, int xo, int[] ys, int yo, int n, int c) { setARGBColor(c); for (int i = 0; i < n; i++) { int j = (i + 1) % n; g.drawLine(xs[xo + i], ys[yo + i], xs[xo + j], ys[yo + j]); } }
    public void fillPolygon(int[] xs, int xo, int[] ys, int yo, int n, int c) { setARGBColor(c); for (int i = 1; i + 1 < n; i++) g.fillTriangle(xs[xo], ys[yo], xs[xo + i], ys[yo + i], xs[xo + i + 1], ys[yo + i + 1]); }
    public void drawPixels(int[] p, boolean t, int o, int s, int x, int y, int w, int h, int m, int f) { g.drawRGB(p, o, s, x, y, w, h, t || f == TYPE_INT_8888_ARGB); }
    public void drawPixels(short[] p, boolean t, int o, int s, int x, int y, int w, int h, int m, int f) {
      int[] q = new int[w * h];
      for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
        int v = p[o + r * s + c] & 0xffff, a, rr, gg, bb;
        if (f == TYPE_USHORT_4444_ARGB) { a = (v >> 12) * 17; rr = ((v >> 8) & 15) * 17; gg = ((v >> 4) & 15) * 17; bb = (v & 15) * 17; }
        else if (f == TYPE_USHORT_565_RGB) { a = 255; rr = (v >> 11) << 3; gg = ((v >> 5) & 63) << 2; bb = (v & 31) << 3; }
        else if (f == TYPE_USHORT_1555_ARGB) { a = (v >> 15) * 255; rr = ((v >> 10) & 31) << 3; gg = ((v >> 5) & 31) << 3; bb = (v & 31) << 3; }
        else { a = 255; rr = ((v >> 8) & 15) * 17; gg = ((v >> 4) & 15) * 17; bb = (v & 15) * 17; }
        q[r * w + c] = (a << 24) | (rr << 16) | (gg << 8) | bb;
      }
      g.drawRGB(q, 0, w, x, y, w, h, true);
    }
    public void drawPixels(byte[] p, byte[] mask, int o, int s, int x, int y, int w, int h, int m, int f) {
      int[] q = new int[w * h];
      for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) {
        int bit = o * 8 + r * s + c;   // 1-bit gray: 1 = black
        boolean on = (p[bit >> 3] & (0x80 >> (bit & 7))) != 0;
        boolean vis = mask == null || (mask[bit >> 3] & (0x80 >> (bit & 7))) != 0;
        q[r * w + c] = vis ? (on ? 0xff000000 : 0xffffffff) : 0;
      }
      g.drawRGB(q, 0, w, x, y, w, h, true);
    }
    public void getPixels(int[] p, int o, int s, int x, int y, int w, int h, int f) {}
    public void getPixels(short[] p, int o, int s, int x, int y, int w, int h, int f) {}
    public int getNativePixelFormat() { return TYPE_USHORT_565_RGB; }
    public int getAlphaComponent() { return alpha; }
  }
}
