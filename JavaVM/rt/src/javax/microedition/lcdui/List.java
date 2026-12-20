package javax.microedition.lcdui;
public class List extends TextScreen implements Choice {
  public static final Command SELECT_COMMAND = new Command("", Command.SCREEN, 0);
  int type; Command selCmd = SELECT_COMMAND;
  public List(String t, int ty) { title = t; type = ty; sel = 0; }
  public List(String t, int ty, String[] items, Image[] imgs) { this(t, ty); for (int i = 0; i < items.length; i++) append(items[i], null); }
  public int append(String s, Image i) { lines.addElement(s); return lines.size() - 1; }
  public void insert(int at, String s, Image i) { lines.insertElementAt(s, at); }
  public void delete(int i) { lines.removeElementAt(i); if (sel >= lines.size()) sel = lines.size() - 1; }
  public void deleteAll() { lines.removeAllElements(); sel = 0; }
  public void set(int i, String s, Image im) { lines.setElementAt(s, i); }
  public int size() { return lines.size(); }
  public String getString(int i) { return (String) lines.elementAt(i); }
  public int getSelectedIndex() { return sel; }
  public void setSelectedIndex(int i, boolean b) { if (b) sel = i; }
  public boolean isSelected(int i) { return i == sel; }
  public void setSelectCommand(Command c) { selCmd = c; }
  boolean key0(int code, boolean down) {
    if (super.key0(code, down)) return true;
    if (down && code == -5 && listener != null && type == IMPLICIT) { listener.commandAction(selCmd, this); return true; }
    return false;
  }
}
