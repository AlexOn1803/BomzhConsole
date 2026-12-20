package java.lang;
public final class StringBuilder implements CharSequence {
  private char[] v; private int n;
  public StringBuilder() { v = new char[16]; }
  public StringBuilder(int cap) { v = new char[cap < 1 ? 1 : cap]; }
  public StringBuilder(String s) { v = new char[s.length() + 16]; append(s); }
  private void grow(int need) { if (need > v.length) { int c = v.length * 2 + 2; if (c < need) c = need; char[] w = new char[c]; System.arraycopy(v, 0, w, 0, n); v = w; } }
  public int length() { return n; }
  public int capacity() { return v.length; }
  public void ensureCapacity(int c) { grow(c); }
  public void setLength(int l) { grow(l); for (int i = n; i < l; i++) v[i] = 0; n = l; }
  public char charAt(int i) { if (i < 0 || i >= n) throw new StringIndexOutOfBoundsException(i); return v[i]; }
  public void setCharAt(int i, char c) { if (i < 0 || i >= n) throw new StringIndexOutOfBoundsException(i); v[i] = c; }
  public void getChars(int b, int e, char[] d, int db) { System.arraycopy(v, b, d, db, e - b); }
  public StringBuilder append(String s) { if (s == null) s = "null"; int l = s.length(); grow(n + l); s.getChars(0, l, v, n); n += l; return this; }
  public StringBuilder append(Object o) { return append(String.valueOf(o)); }
  public StringBuilder append(char[] c) { return append(c, 0, c.length); }
  public StringBuilder append(char[] c, int o, int l) { grow(n + l); System.arraycopy(c, o, v, n, l); n += l; return this; }
  public StringBuilder append(boolean b) { return append(b ? "true" : "false"); }
  public StringBuilder append(char c) { grow(n + 1); v[n++] = c; return this; }
  public StringBuilder append(int i) { return append(Integer.toString(i)); }
  public StringBuilder append(long l) { return append(Long.toString(l)); }
  public StringBuilder append(float f) { return append(Float.toString(f)); }
  public StringBuilder append(double d) { return append(Double.toString(d)); }
  public StringBuilder append(CharSequence s) { return append(s.toString()); }
  public StringBuilder insert(int at, String s) { if (s == null) s = "null"; int l = s.length(); grow(n + l); System.arraycopy(v, at, v, at + l, n - at); s.getChars(0, l, v, at); n += l; return this; }
  public StringBuilder insert(int at, char c) { grow(n + 1); System.arraycopy(v, at, v, at + 1, n - at); v[at] = c; n++; return this; }
  public StringBuilder insert(int at, int i) { return insert(at, Integer.toString(i)); }
  public StringBuilder insert(int at, Object o) { return insert(at, String.valueOf(o)); }
  public StringBuilder insert(int at, boolean b) { return insert(at, String.valueOf(b)); }
  public StringBuilder insert(int at, long l) { return insert(at, Long.toString(l)); }
  public StringBuilder delete(int b, int e) { if (e > n) e = n; if (b < 0 || b > e) throw new StringIndexOutOfBoundsException(); System.arraycopy(v, e, v, b, n - e); n -= e - b; return this; }
  public StringBuilder deleteCharAt(int i) { return delete(i, i + 1); }
  public StringBuilder reverse() { for (int i = 0, j = n - 1; i < j; i++, j--) { char t = v[i]; v[i] = v[j]; v[j] = t; } return this; }
  public StringBuilder replace(int b, int e, String s) { delete(b, e); return insert(b, s); }
  public int indexOf(String s) { return toString().indexOf(s); }
  public String substring(int b) { return new String(v, b, n - b); }
  public String substring(int b, int e) { return new String(v, b, e - b); }
  public String toString() { return new String(v, 0, n); }
}
