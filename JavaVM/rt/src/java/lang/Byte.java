package java.lang;
public final class Byte {
  public static final byte MIN_VALUE = (byte) -128, MAX_VALUE = (byte) 127;
  private final byte v;
  public Byte(byte x) { v = x; }
  public byte byteValue() { return v; }
  public int intValue() { return v; }
  public int hashCode() { return v; }
  public boolean equals(Object o) { return o instanceof Byte && ((Byte) o).v == v; }
  public String toString() { return Integer.toString(v); }
  public static byte parseByte(String s) { return parseByte(s, 10); }
  public static byte parseByte(String s, int r) { int i = Integer.parseInt(s, r); if (i < MIN_VALUE || i > MAX_VALUE) throw new NumberFormatException(s); return (byte) i; }
}
