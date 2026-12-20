package javax.microedition.lcdui;
public class Form extends TextScreen {
  java.util.Vector items = new java.util.Vector();
  public Form(String t) { title = t; }
  public Form(String t, Item[] it) { title = t; if (it != null) for (int i = 0; i < it.length; i++) append(it[i]); }
  public int append(String s) { wrapInto(s); return items.size() - 1; }
  public int append(Image i) { return items.size() - 1; }
  public int append(Item i) {
    items.addElement(i);
    if (i.label != null) wrapInto(i.label);
    if (i instanceof StringItem && ((StringItem) i).text != null) wrapInto(((StringItem) i).text);
    if (i instanceof TextField && ((TextField) i).text != null) wrapInto("> " + ((TextField) i).text);
    return items.size() - 1;
  }
  public void deleteAll() { items.removeAllElements(); lines.removeAllElements(); }
  public int size() { return items.size(); }
  public Item get(int i) { return (Item) items.elementAt(i); }
  public void setItemStateListener(ItemStateListener l) {}
}
