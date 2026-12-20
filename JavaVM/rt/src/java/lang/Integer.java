package java.lang;
public final class Integer {
  public static final int MIN_VALUE = 0x80000000, MAX_VALUE = 0x7fffffff;
  private final int v;
  public Integer(int i) { v = i; }
  public int intValue() { return v; } public long longValue() { return v; } public byte byteValue() { return (byte) v; } public short shortValue() { return (short) v; }
  public float floatValue() { return v; } public double doubleValue() { return v; }
  public int hashCode() { return v; }
  public boolean equals(Object o) { return o instanceof Integer && ((Integer) o).v == v; }
  public String toString() { return toString(v); }
  public static Integer valueOf(int i) { return new Integer(i); }
  public static Integer valueOf(String s) { return new Integer(parseInt(s)); }
  public static Integer valueOf(String s, int r) { return new Integer(parseInt(s, r)); }
  public static String toString(int i) { return toString(i, 10); }
  public static String toString(int i, int r) { return Long.toString(i, r); }
  public static String toHexString(int i) { return Long.toString(i & 0xffffffffL, 16); }
  public static String toOctalString(int i) { return Long.toString(i & 0xffffffffL, 8); }
  public static String toBinaryString(int i) { return Long.toString(i & 0xffffffffL, 2); }
  public static int parseInt(String s) { return parseInt(s, 10); }
  public static int parseInt(String s, int r) {
    long l = Long.parseLong(s, r);
    if (l < MIN_VALUE || l > MAX_VALUE) throw new NumberFormatException(s);
    return (int) l;
  }
}
