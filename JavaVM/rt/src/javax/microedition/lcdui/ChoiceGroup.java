package javax.microedition.lcdui;
public class ChoiceGroup extends Item implements Choice {
  java.util.Vector s = new java.util.Vector(); int sel;
  public ChoiceGroup(String l, int t) { label = l; }
  public ChoiceGroup(String l, int t, String[] e, Image[] i) { label = l; for (int k = 0; k < e.length; k++) s.addElement(e[k]); }
  public int size() { return s.size(); }
  public String getString(int i) { return (String) s.elementAt(i); }
  public int getSelectedIndex() { return sel; }
  public void setSelectedIndex(int i, boolean b) { if (b) sel = i; }
  public int append(String x, Image i) { s.addElement(x); return s.size() - 1; }
}
