package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public class Sprite extends Layer {
  public static final int TRANS_NONE = 0, TRANS_ROT90 = 5, TRANS_ROT180 = 3, TRANS_ROT270 = 6, TRANS_MIRROR = 2, TRANS_MIRROR_ROT90 = 7, TRANS_MIRROR_ROT180 = 1, TRANS_MIRROR_ROT270 = 4;
  Image img; int fw, fh, frame, transform; int[] seq; int seqPos;
  public Sprite(Image i) { this(i, i.getWidth(), i.getHeight()); }
  public Sprite(Image i, int w, int h) { img = i; fw = w; fh = h; width = w; height = h; }
  public Sprite(Sprite s) { this(s.img, s.fw, s.fh); }
  public void setImage(Image i, int w, int h) { img = i; fw = w; fh = h; width = w; height = h; }
  public int getRawFrameCount() { return (img.getWidth() / fw) * (img.getHeight() / fh); }
  public int getFrameSequenceLength() { return seq != null ? seq.length : getRawFrameCount(); }
  public void setFrameSequence(int[] s) { seq = s; seqPos = 0; frame = s != null && s.length > 0 ? s[0] : 0; }
  public void setFrame(int f) { seqPos = f; frame = seq != null ? seq[f] : f; }
  public int getFrame() { return seqPos; }
  public void nextFrame() { setFrame((seqPos + 1) % getFrameSequenceLength()); }
  public void prevFrame() { setFrame((seqPos + getFrameSequenceLength() - 1) % getFrameSequenceLength()); }
  public void setTransform(int t) { transform = t; }
  public void defineReferencePixel(int x, int y) {}
  public void setRefPixelPosition(int x, int y) { setPosition(x, y); }
  public void defineCollisionRectangle(int x, int y, int w, int h) {}
  public boolean collidesWith(Sprite s, boolean pixel) { return s.visible && visible && x < s.x + s.width && s.x < x + width && y < s.y + s.height && s.y < y + height; }
  public boolean collidesWith(Image i, int ix, int iy, boolean pixel) { return x < ix + i.getWidth() && ix < x + width && y < iy + i.getHeight() && iy < y + height; }
  public void paint(Graphics g) {
    if (!visible) return;
    int cols = img.getWidth() / fw;
    g.drawRegion(img, (frame % cols) * fw, (frame / cols) * fh, fw, fh, transform, x, y, Graphics.TOP | Graphics.LEFT);
  }
}
