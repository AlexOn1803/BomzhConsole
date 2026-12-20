package java.lang;
public final class Short {
  public static final short MIN_VALUE = (short) -32768, MAX_VALUE = (short) 32767;
  private final short v;
  public Short(short x) { v = x; }
  public short shortValue() { return v; }
  public int intValue() { return v; }
  public int hashCode() { return v; }
  public boolean equals(Object o) { return o instanceof Short && ((Short) o).v == v; }
  public String toString() { return Integer.toString(v); }
  public static short parseShort(String s) { return parseShort(s, 10); }
  public static short parseShort(String s, int r) { int i = Integer.parseInt(s, r); if (i < MIN_VALUE || i > MAX_VALUE) throw new NumberFormatException(s); return (short) i; }
}
