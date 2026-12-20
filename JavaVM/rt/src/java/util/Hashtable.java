package java.util;
public class Hashtable {
  private static class E { int h; Object k, v; E next; E(int h, Object k, Object v, E n) { this.h = h; this.k = k; this.v = v; next = n; } }
  private E[] t; private int count;
  public Hashtable() { this(11); }
  public Hashtable(int cap) { t = new E[cap < 1 ? 1 : cap]; }
  public int size() { return count; }
  public boolean isEmpty() { return count == 0; }
  private int idx(int h) { return (h & 0x7fffffff) % t.length; }
  public synchronized Object get(Object k) { int h = k.hashCode(); for (E e = t[idx(h)]; e != null; e = e.next) if (e.h == h && e.k.equals(k)) return e.v; return null; }
  public synchronized boolean containsKey(Object k) { int h = k.hashCode(); for (E e = t[idx(h)]; e != null; e = e.next) if (e.h == h && e.k.equals(k)) return true; return false; }
  public synchronized boolean contains(Object v) { for (int i = 0; i < t.length; i++) for (E e = t[i]; e != null; e = e.next) if (e.v.equals(v)) return true; return false; }
  public synchronized Object put(Object k, Object v) {
    if (v == null) throw new NullPointerException();
    int h = k.hashCode();
    for (E e = t[idx(h)]; e != null; e = e.next) if (e.h == h && e.k.equals(k)) { Object o = e.v; e.v = v; return o; }
    if (count >= t.length * 3 / 4) rehash();
    int i = idx(h); t[i] = new E(h, k, v, t[i]); count++;
    return null;
  }
  protected void rehash() {
    E[] old = t; t = new E[old.length * 2 + 1];
    for (int i = 0; i < old.length; i++) for (E e = old[i]; e != null; ) { E n = e.next; int j = idx(e.h); e.next = t[j]; t[j] = e; e = n; }
  }
  public synchronized Object remove(Object k) {
    int h = k.hashCode(), i = idx(h);
    for (E e = t[i], p = null; e != null; p = e, e = e.next) if (e.h == h && e.k.equals(k)) { if (p == null) t[i] = e.next; else p.next = e.next; count--; return e.v; }
    return null;
  }
  public synchronized void clear() { for (int i = 0; i < t.length; i++) t[i] = null; count = 0; }
  private Enumeration en(final boolean keys) {
    final Vector v = new Vector(count);
    for (int i = 0; i < t.length; i++) for (E e = t[i]; e != null; e = e.next) v.addElement(keys ? e.k : e.v);
    return v.elements();
  }
  public synchronized Enumeration keys() { return en(true); }
  public synchronized Enumeration elements() { return en(false); }
  public synchronized String toString() {
    StringBuffer b = new StringBuffer("{"); boolean first = true;
    for (int i = 0; i < t.length; i++) for (E e = t[i]; e != null; e = e.next) { if (!first) b.append(", "); first = false; b.append(String.valueOf(e.k)).append("=").append(String.valueOf(e.v)); }
    return b.append("}").toString();
  }
}
