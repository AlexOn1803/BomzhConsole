package java.lang;
public final class Long {
  public static final long MIN_VALUE = 0x8000000000000000L, MAX_VALUE = 0x7fffffffffffffffL;
  private final long v;
  public Long(long l) { v = l; }
  public long longValue() { return v; } public int intValue() { return (int) v; } public float floatValue() { return v; } public double doubleValue() { return v; }
  public int hashCode() { return (int) (v ^ (v >>> 32)); }
  public boolean equals(Object o) { return o instanceof Long && ((Long) o).v == v; }
  public String toString() { return toString(v); }
  public static String toString(long l) { return toString(l, 10); }
  public static String toString(long l, int r) {
    if (l == 0) return "0";
    if (r < 2 || r > 36) r = 10;
    char[] b = new char[65]; int p = 65; boolean neg = l < 0;
    if (!neg) l = -l;
    while (l != 0) { b[--p] = Character.forDigit((int) -(l % r), r); l /= r; }
    if (neg) b[--p] = '-';
    return new String(b, p, 65 - p);
  }
  public static long parseLong(String s) { return parseLong(s, 10); }
  public static long parseLong(String s, int r) {
    if (s == null || s.length() == 0) throw new NumberFormatException(s);
    int i = 0; boolean neg = false; char c0 = s.charAt(0);
    if (c0 == '-' || c0 == '+') { neg = c0 == '-'; i = 1; if (s.length() == 1) throw new NumberFormatException(s); }
    long v = 0;
    for (; i < s.length(); i++) { int d = Character.digit(s.charAt(i), r); if (d < 0) throw new NumberFormatException(s); v = v * r + d; }
    return neg ? -v : v;
  }
}
