package java.lang;
public final class Double {
  public static final double POSITIVE_INFINITY = 1.0 / 0.0, NEGATIVE_INFINITY = -1.0 / 0.0, NaN = 0.0 / 0.0, MAX_VALUE = 1.7976931348623157e+308, MIN_VALUE = 4.9e-324;
  private final double v;
  public Double(double d) { v = d; }
  public double doubleValue() { return v; } public float floatValue() { return (float) v; } public int intValue() { return (int) v; } public long longValue() { return (long) v; }
  public static native long doubleToLongBits(double d);
  public static native double longBitsToDouble(long l);
  public int hashCode() { long b = doubleToLongBits(v); return (int) (b ^ (b >>> 32)); }
  public boolean equals(Object o) { return o instanceof Double && doubleToLongBits(((Double) o).v) == doubleToLongBits(v); }
  public static boolean isNaN(double d) { return d != d; }
  public boolean isNaN() { return v != v; }
  public static boolean isInfinite(double d) { return d == POSITIVE_INFINITY || d == NEGATIVE_INFINITY; }
  public String toString() { return toString(v); }
  public static native String toString(double d);
  public static native double parseDouble(String s);
  public static Double valueOf(String s) { return new Double(parseDouble(s)); }
}
