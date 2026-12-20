package java.lang;
public final class String {
  // layout is known to the VM: value, offset, count, hash
  char[] value; int offset; int count; int hash;
  public String() { value = new char[0]; }
  public String(char[] v) { this(v, 0, v.length); }
  public String(char[] v, int off, int len) {
    if (off < 0 || len < 0 || off + len > v.length) throw new StringIndexOutOfBoundsException();
    value = new char[len]; System.arraycopy(v, off, value, 0, len); count = len;
  }
  public String(String s) { value = s.value; offset = s.offset; count = s.count; }
  public String(StringBuffer sb) { this(sb.toString()); }
  public String(byte[] b) { this(b, 0, b.length); }
  public String(byte[] b, int off, int len) { value = decode(b, off, len, null); count = value.length; }
  public String(byte[] b, int off, int len, String enc) throws java.io.UnsupportedEncodingException { value = decode(b, off, len, enc); count = value.length; }
  public String(byte[] b, String enc) throws java.io.UnsupportedEncodingException { this(b, 0, b.length, enc); }
  static native char[] decode(byte[] b, int off, int len, String enc);
  static native byte[] encode(char[] v, int off, int len, String enc);
  public int length() { return count; }
  public char charAt(int i) { if (i < 0 || i >= count) throw new StringIndexOutOfBoundsException(i); return value[offset + i]; }
  public void getChars(int b, int e, char[] dst, int db) { if (b < 0 || e > count || b > e) throw new StringIndexOutOfBoundsException(); System.arraycopy(value, offset + b, dst, db, e - b); }
  public char[] toCharArray() { char[] c = new char[count]; System.arraycopy(value, offset, c, 0, count); return c; }
  public byte[] getBytes() { return encode(value, offset, count, null); }
  public byte[] getBytes(String enc) throws java.io.UnsupportedEncodingException { return encode(value, offset, count, enc); }
  public boolean equals(Object o) {
    if (this == o) return true;
    if (!(o instanceof String)) return false;
    String s = (String) o;
    if (s.count != count) return false;
    for (int i = 0; i < count; i++) if (value[offset + i] != s.value[s.offset + i]) return false;
    return true;
  }
  public boolean equalsIgnoreCase(String s) {
    if (s == null || s.count != count) return false;
    for (int i = 0; i < count; i++) {
      char a = value[offset + i], c = s.value[s.offset + i];
      if (a != c && Character.toLowerCase(a) != Character.toLowerCase(c) && Character.toUpperCase(a) != Character.toUpperCase(c)) return false;
    }
    return true;
  }
  public int hashCode() {
    int h = hash;
    if (h == 0) { for (int i = 0; i < count; i++) h = 31 * h + value[offset + i]; hash = h; }
    return h;
  }
  public int compareTo(String s) {
    int n = Math.min(count, s.count);
    for (int i = 0; i < n; i++) { int d = value[offset + i] - s.value[s.offset + i]; if (d != 0) return d; }
    return count - s.count;
  }
  public boolean regionMatches(boolean ic, int to, String o, int oo, int len) {
    if (to < 0 || oo < 0 || to + len > count || oo + len > o.count) return false;
    for (int i = 0; i < len; i++) {
      char a = value[offset + to + i], c = o.value[o.offset + oo + i];
      if (a == c) continue;
      if (ic && (Character.toLowerCase(a) == Character.toLowerCase(c) || Character.toUpperCase(a) == Character.toUpperCase(c))) continue;
      return false;
    }
    return true;
  }
  public boolean startsWith(String p, int off) { return regionMatches(false, off, p, 0, p.count); }
  public boolean startsWith(String p) { return startsWith(p, 0); }
  public boolean endsWith(String p) { return regionMatches(false, count - p.count, p, 0, p.count); }
  public int indexOf(int ch) { return indexOf(ch, 0); }
  public int indexOf(int ch, int from) { if (from < 0) from = 0; for (int i = from; i < count; i++) if (value[offset + i] == ch) return i; return -1; }
  public int lastIndexOf(int ch) { return lastIndexOf(ch, count - 1); }
  public int lastIndexOf(int ch, int from) { if (from >= count) from = count - 1; for (int i = from; i >= 0; i--) if (value[offset + i] == ch) return i; return -1; }
  public int indexOf(String s) { return indexOf(s, 0); }
  public int indexOf(String s, int from) {
    if (from < 0) from = 0;
    for (int i = from; i + s.count <= count; i++) if (regionMatches(false, i, s, 0, s.count)) return i;
    return -1;
  }
  public int lastIndexOf(String s) { for (int i = count - s.count; i >= 0; i--) if (regionMatches(false, i, s, 0, s.count)) return i; return -1; }
  public String substring(int b) { return substring(b, count); }
  public String substring(int b, int e) {
    if (b < 0 || e > count || b > e) throw new StringIndexOutOfBoundsException();
    if (b == 0 && e == count) return this;
    String s = new String(); s.value = value; s.offset = offset + b; s.count = e - b; return s;
  }
  public String concat(String s) {
    if (s.count == 0) return this;
    char[] c = new char[count + s.count];
    System.arraycopy(value, offset, c, 0, count); System.arraycopy(s.value, s.offset, c, count, s.count);
    String r = new String(); r.value = c; r.count = c.length; return r;
  }
  public String replace(char a, char b) {
    char[] c = toCharArray();
    for (int i = 0; i < c.length; i++) if (c[i] == a) c[i] = b;
    String r = new String(); r.value = c; r.count = c.length; return r;
  }
  public String toLowerCase() { char[] c = toCharArray(); for (int i = 0; i < c.length; i++) c[i] = Character.toLowerCase(c[i]); String r = new String(); r.value = c; r.count = c.length; return r; }
  public String toUpperCase() { char[] c = toCharArray(); for (int i = 0; i < c.length; i++) c[i] = Character.toUpperCase(c[i]); String r = new String(); r.value = c; r.count = c.length; return r; }
  public String trim() {
    int b = 0, e = count;
    while (b < e && value[offset + b] <= ' ') b++;
    while (e > b && value[offset + e - 1] <= ' ') e--;
    return substring(b, e);
  }
  public String toString() { return this; }
  public native String intern();
  public static String valueOf(Object o) { return o == null ? "null" : o.toString(); }
  public static String valueOf(char[] c) { return new String(c); }
  public static String valueOf(char[] c, int o, int n) { return new String(c, o, n); }
  public static String valueOf(boolean b) { return b ? "true" : "false"; }
  public static String valueOf(char c) { char[] a = {c}; return new String(a); }
  public static String valueOf(int i) { return Integer.toString(i); }
  public static String valueOf(long l) { return Long.toString(l); }
  public static String valueOf(float f) { return Float.toString(f); }
  public static String valueOf(double d) { return Double.toString(d); }
}
