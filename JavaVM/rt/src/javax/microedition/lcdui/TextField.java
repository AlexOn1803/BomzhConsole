package javax.microedition.lcdui;
public class TextField extends Item {
  public static final int ANY = 0, EMAILADDR = 1, NUMERIC = 2, PHONENUMBER = 3, URL = 4, DECIMAL = 5, PASSWORD = 0x10000, UNEDITABLE = 0x20000, CONSTRAINT_MASK = 0xffff;
  String text; int max, constraints;
  public TextField(String l, String t, int m, int c) { label = l; text = t; max = m; constraints = c; }
  public String getString() { return text == null ? "" : text; }
  public void setString(String s) { text = s; }
  public int getMaxSize() { return max; }
  public int size() { return getString().length(); }
  public int getConstraints() { return constraints; }
}
