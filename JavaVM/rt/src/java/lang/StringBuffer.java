package java.lang;
public final class StringBuffer implements CharSequence {
  private char[] v; private int n;
  public StringBuffer() { v = new char[16]; }
  public StringBuffer(int cap) { v = new char[cap < 1 ? 1 : cap]; }
  public StringBuffer(String s) { v = new char[s.length() + 16]; append(s); }
  private void grow(int need) { if (need > v.length) { int c = v.length * 2 + 2; if (c < need) c = need; char[] w = new char[c]; System.arraycopy(v, 0, w, 0, n); v = w; } }
  public int length() { return n; }
  public int capacity() { return v.length; }
  public void ensureCapacity(int c) { grow(c); }
  public void setLength(int l) { grow(l); for (int i = n; i < l; i++) v[i] = 0; n = l; }
  public char charAt(int i) { if (i < 0 || i >= n) throw new StringIndexOutOfBoundsException(i); return v[i]; }
  public void setCharAt(int i, char c) { if (i < 0 || i >= n) throw new StringIndexOutOfBoundsException(i); v[i] = c; }
  public void getChars(int b, int e, char[] d, int db) { System.arraycopy(v, b, d, db, e - b); }
  public StringBuffer append(String s) { if (s == null) s = "null"; int l = s.length(); grow(n + l); s.getChars(0, l, v, n); n += l; return this; }
  public StringBuffer append(Object o) { return append(String.valueOf(o)); }
  public StringBuffer append(char[] c) { return append(c, 0, c.length); }
  public StringBuffer append(char[] c, int o, int l) { grow(n + l); System.arraycopy(c, o, v, n, l); n += l; return this; }
  public StringBuffer append(boolean b) { return append(b ? "true" : "false"); }
  public StringBuffer append(char c) { grow(n + 1); v[n++] = c; return this; }
  public StringBuffer append(int i) { return append(Integer.toString(i)); }
  public StringBuffer append(long l) { return append(Long.toString(l)); }
  public StringBuffer append(float f) { return append(Float.toString(f)); }
  public StringBuffer append(double d) { return append(Double.toString(d)); }
  public StringBuffer append(CharSequence s) { return append(s.toString()); }
  public StringBuffer insert(int at, String s) { if (s == null) s = "null"; int l = s.length(); grow(n + l); System.arraycopy(v, at, v, at + l, n - at); s.getChars(0, l, v, at); n += l; return this; }
  public StringBuffer insert(int at, char c) { grow(n + 1); System.arraycopy(v, at, v, at + 1, n - at); v[at] = c; n++; return this; }
  public StringBuffer insert(int at, int i) { return insert(at, Integer.toString(i)); }
  public StringBuffer insert(int at, Object o) { return insert(at, String.valueOf(o)); }
  public StringBuffer insert(int at, boolean b) { return insert(at, String.valueOf(b)); }
  public StringBuffer insert(int at, long l) { return insert(at, Long.toString(l)); }
  public StringBuffer delete(int b, int e) { if (e > n) e = n; if (b < 0 || b > e) throw new StringIndexOutOfBoundsException(); System.arraycopy(v, e, v, b, n - e); n -= e - b; return this; }
  public StringBuffer deleteCharAt(int i) { return delete(i, i + 1); }
  public StringBuffer reverse() { for (int i = 0, j = n - 1; i < j; i++, j--) { char t = v[i]; v[i] = v[j]; v[j] = t; } return this; }
  public StringBuffer replace(int b, int e, String s) { delete(b, e); return insert(b, s); }
  public int indexOf(String s) { return toString().indexOf(s); }
  public String substring(int b) { return new String(v, b, n - b); }
  public String substring(int b, int e) { return new String(v, b, e - b); }
  public String toString() { return new String(v, 0, n); }
}
