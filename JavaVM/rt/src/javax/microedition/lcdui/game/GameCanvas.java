package javax.microedition.lcdui.game;
import javax.microedition.lcdui.*;
public abstract class GameCanvas extends Canvas {
  public static final int UP_PRESSED = 1 << UP, DOWN_PRESSED = 1 << DOWN, LEFT_PRESSED = 1 << LEFT, RIGHT_PRESSED = 1 << RIGHT, FIRE_PRESSED = 1 << FIRE,
    GAME_A_PRESSED = 1 << GAME_A, GAME_B_PRESSED = 1 << GAME_B, GAME_C_PRESSED = 1 << GAME_C, GAME_D_PRESSED = 1 << GAME_D;
  private final Image buffer; private int held, latched;
  protected GameCanvas(boolean suppressKeyEvents) { buffer = Image.createImage(getWidth(), getHeight()); }
  protected Graphics getGraphics() { return buffer.getGraphics(); }
  public int getKeyStates() { int s = held | latched; latched = 0; return s; }
  public void keyState(int code, int kind) {
    int a = getGameAction(code); if (a == 0) return;
    if (kind == 0) { held |= 1 << a; latched |= 1 << a; } else if (kind == 1) held &= ~(1 << a);
  }
  public void paint(Graphics g) { g.drawImage(buffer, 0, 0, 0); }
  public void flushGraphics() { DisplayHook.flush(buffer); }
  public void flushGraphics(int x, int y, int w, int h) { flushGraphics(); }
}
