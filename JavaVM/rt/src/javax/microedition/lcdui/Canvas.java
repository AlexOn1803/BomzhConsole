package javax.microedition.lcdui;
public abstract class Canvas extends Displayable {
  public static final int UP = 1, DOWN = 6, LEFT = 2, RIGHT = 5, FIRE = 8, GAME_A = 9, GAME_B = 10, GAME_C = 11, GAME_D = 12;
  public static final int KEY_NUM0 = 48, KEY_NUM1 = 49, KEY_NUM2 = 50, KEY_NUM3 = 51, KEY_NUM4 = 52, KEY_NUM5 = 53, KEY_NUM6 = 54, KEY_NUM7 = 55, KEY_NUM8 = 56, KEY_NUM9 = 57, KEY_STAR = 42, KEY_POUND = 35;
  boolean fullScreen;
  protected Canvas() {}
  public boolean isDoubleBuffered() { return true; }
  public boolean hasPointerEvents() { return false; }
  public boolean hasPointerMotionEvents() { return false; }
  public boolean hasRepeatEvents() { return true; }
  public int getKeyCode(int action) {
    switch (action) { case UP: return -1; case DOWN: return -2; case LEFT: return -3; case RIGHT: return -4; case FIRE: return -5;
      case GAME_A: return KEY_NUM1; case GAME_B: return KEY_NUM3; case GAME_C: return KEY_NUM7; case GAME_D: return KEY_NUM9; }
    throw new IllegalArgumentException();
  }
  public String getKeyName(int code) {
    switch (code) { case -1: return "Up"; case -2: return "Down"; case -3: return "Left"; case -4: return "Right"; case -5: return "Select"; case -6: return "Soft1"; case -7: return "Soft2"; }
    return code > 0 ? String.valueOf((char) code) : "Key" + code;
  }
  public int getGameAction(int code) {
    switch (code) {
      case -1: case KEY_NUM2: return UP;
      case -2: case KEY_NUM8: return DOWN;
      case -3: case KEY_NUM4: return LEFT;
      case -4: case KEY_NUM6: return RIGHT;
      case -5: case KEY_NUM5: return FIRE;
      case KEY_NUM1: return GAME_A; case KEY_NUM3: return GAME_B; case KEY_NUM7: return GAME_C; case KEY_NUM9: return GAME_D;
    }
    return 0;
  }
  public void setFullScreenMode(boolean m) { fullScreen = m; }
  protected void keyPressed(int code) {}
  protected void keyReleased(int code) {}
  protected void keyRepeated(int code) {}
  protected void pointerPressed(int x, int y) {}
  protected void pointerReleased(int x, int y) {}
  protected void pointerDragged(int x, int y) {}
  public final void repaint(int x, int y, int w, int h) { Display.requestRepaint(this); }
  public final void repaint() { Display.requestRepaint(this); }
  public final void serviceRepaints() { Display.serviceRepaints(this); }
  protected void showNotify() {}
  protected void hideNotify() {}
  protected abstract void paint(Graphics g);
  void showNotify0() { showNotify(); }
  void hideNotify0() { hideNotify(); }
  void paint0(Graphics g) { paint(g); }
  void dispatchKey(int code, int kind) {   // 0 pressed, 1 released, 2 repeated
    if (kind == 0) keyPressed(code); else if (kind == 1) keyReleased(code); else keyRepeated(code);
  }
}
