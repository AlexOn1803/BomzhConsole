package java.lang;
public final class Float {
  public static final float POSITIVE_INFINITY = 1.0f / 0.0f, NEGATIVE_INFINITY = -1.0f / 0.0f, NaN = 0.0f / 0.0f, MAX_VALUE = 3.4028235e+38f, MIN_VALUE = 1.4e-45f;
  private final float v;
  public Float(float f) { v = f; }
  public Float(double d) { v = (float) d; }
  public float floatValue() { return v; } public double doubleValue() { return v; } public int intValue() { return (int) v; } public long longValue() { return (long) v; }
  public static native int floatToIntBits(float f);
  public static native float intBitsToFloat(int i);
  public int hashCode() { return floatToIntBits(v); }
  public boolean equals(Object o) { return o instanceof Float && floatToIntBits(((Float) o).v) == floatToIntBits(v); }
  public static boolean isNaN(float f) { return f != f; }
  public boolean isNaN() { return v != v; }
  public static boolean isInfinite(float f) { return f == POSITIVE_INFINITY || f == NEGATIVE_INFINITY; }
  public String toString() { return toString(v); }
  public static String toString(float f) { return Double.toString(f); }
  public static float parseFloat(String s) { return (float) Double.parseDouble(s); }
  public static Float valueOf(String s) { return new Float(parseFloat(s)); }
}
