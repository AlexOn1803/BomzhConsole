package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public class TiledLayer extends Layer {
  Image img; int tw, th, cols, rows; int[] cells; int[] anim = new int[4]; int nAnim;
  public TiledLayer(int c, int r, Image i, int w, int h) { cols = c; rows = r; img = i; tw = w; th = h; cells = new int[c * r]; width = c * w; height = r * h; }
  public void setStaticTileSet(Image i, int w, int h) { img = i; tw = w; th = h; }
  public int createAnimatedTile(int st) { if (nAnim == anim.length) { int[] a = new int[nAnim * 2]; System.arraycopy(anim, 0, a, 0, nAnim); anim = a; } anim[nAnim++] = st; return -nAnim; }
  public void setAnimatedTile(int i, int st) { anim[-i - 1] = st; }
  public int getAnimatedTile(int i) { return anim[-i - 1]; }
  public void setCell(int c, int r, int t) { cells[r * cols + c] = t; }
  public int getCell(int c, int r) { return cells[r * cols + c]; }
  public void fillCells(int c, int r, int w, int h, int t) { for (int y = r; y < r + h; y++) for (int x = c; x < c + w; x++) setCell(x, y, t); }
  public final int getCellWidth() { return tw; } public final int getCellHeight() { return th; } public final int getColumns() { return cols; } public final int getRows() { return rows; }
  public void paint(Graphics g) {
    if (!visible) return;
    int perRow = img.getWidth() / tw;
    for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
      int t = cells[r * cols + c]; if (t < 0) t = anim[-t - 1]; if (t == 0) continue;
      t--;
      g.drawRegion(img, (t % perRow) * tw, (t / perRow) * th, tw, th, 0, x + c * tw, y + r * th, Graphics.TOP | Graphics.LEFT);
    }
  }
}
