package javax.microedition.lcdui;
public class Image {
  final int id, w, h; final boolean mutable;
  private Image(int id, boolean m) { this.id = id; w = width0(id); h = height0(id); mutable = m; }
  static native int create0(int w, int h);
  static native int decode0(byte[] b, int off, int len);
  static native int rgb0(int[] argb, int w, int h, boolean alpha);
  static native int copy0(int src, int x, int y, int w, int h, int transform);
  static native int width0(int id);
  static native int height0(int id);
  static native void free0(int id);
  static native void getRGB0(int id, int[] out, int off, int scan, int x, int y, int w, int h);
  public static Image createImage(int w, int h) { if (w <= 0 || h <= 0) throw new IllegalArgumentException(); return new Image(create0(w, h), true); }
  public static Image createImage(byte[] b, int off, int len) {
    int id = decode0(b, off, len);
    if (id == 0) throw new IllegalArgumentException("bad image data");
    return new Image(id, false);
  }
  public static Image createImage(String name) throws java.io.IOException {
    java.io.InputStream in = Image.class.getResourceAsStream(name.startsWith("/") ? name : "/" + name);
    if (in == null) throw new java.io.IOException("no image " + name);
    return createImage(in);
  }
  public static Image createImage(java.io.InputStream in) throws java.io.IOException {
    java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream(1024);
    byte[] buf = new byte[1024]; int n;
    while ((n = in.read(buf)) > 0) o.write(buf, 0, n);
    byte[] b = o.toByteArray();
    return createImage(b, 0, b.length);
  }
  public static Image createImage(Image src) { return src.mutable ? new Image(copy0(src.id, 0, 0, src.w, src.h, 0), false) : src; }
  public static Image createImage(Image src, int x, int y, int w, int h, int transform) { return new Image(copy0(src.id, x, y, w, h, transform), false); }
  public static Image createRGBImage(int[] rgb, int w, int h, boolean alpha) { return new Image(rgb0(rgb, w, h, alpha), false); }
  public Graphics getGraphics() { if (!mutable) throw new IllegalStateException(); return new Graphics(this); }
  public int getWidth() { return w; }
  public int getHeight() { return h; }
  public boolean isMutable() { return mutable; }
  public void getRGB(int[] out, int off, int scan, int x, int y, int w, int h) { getRGB0(id, out, off, scan, x, y, w, h); }
  // the VM frees the native pixels when the Image object is collected (see finalize hook in the VM)
}
