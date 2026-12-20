package javax.microedition.lcdui;
public class TextBox extends TextScreen {
  String text; int max;
  public TextBox(String t, String txt, int m, int c) { title = t; text = txt == null ? "" : txt; max = m; wrapInto(text.length() == 0 ? " " : text); }
  public String getString() { return text; }
  public void setString(String s) { text = s; lines.removeAllElements(); wrapInto(s); }
  public int size() { return text.length(); }
  public int getMaxSize() { return max; }
}
