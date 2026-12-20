package javax.microedition.lcdui;
public class Gauge extends Item { int v, max; public Gauge(String l, boolean i, int m, int v0) { label = l; max = m; v = v0; } public int getValue() { return v; } public void setValue(int x) { v = x; } public int getMaxValue() { return max; } }
