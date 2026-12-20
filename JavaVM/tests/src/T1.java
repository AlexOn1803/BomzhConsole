import java.util.*;
public class T1 implements Runnable {
  static int sInit = compute();
  static int compute() { return 41 + 1; }
  interface Shape { int area(); }
  static class Sq implements Shape { int s; Sq(int s) { this.s = s; } public int area() { return s * s; } public String toString() { return "Sq" + s; } }
  static abstract class Base { abstract String name(); String hello() { return "hi " + name(); } }
  static class Kid extends Base { String name() { return "kid"; } }
  static int fails = 0;
  static void check(String what, boolean ok) { if (!ok) { fails++; System.out.println("FAIL " + what); } }
  static final Object lock = new Object();
  static int counter;
  public void run() {
    check("static init", sInit == 42);
    // ints & longs
    int a = 7, b = -3;
    check("idiv", a / b == -2 && a % b == 1);
    check("shift", (-16 >> 2) == -4 && (-16 >>> 28) == 15 && (1 << 33) == 2);
    long l = 1234567890123L; l *= 3;
    check("long", l == 3703703670369L && (l >> 3) == 462962958796L);
    check("long div", Long.MIN_VALUE / -1 == Long.MIN_VALUE);
    check("int min", Integer.MIN_VALUE / -1 == Integer.MIN_VALUE);
    double d = 1.5; float f = 2.25f;
    check("double", d * f == 3.375 && (int) 3.99 == 3 && (int) -3.99 == -3 && (long) 1e30 == Long.MAX_VALUE);
    check("double str", String.valueOf(3.375).equals("3.375") && String.valueOf(2.0).equals("2.0"));
    check("float str", String.valueOf(0.1f).length() > 0);
    check("math", Math.abs(-5) == 5 && Math.max(3, 9) == 9 && Math.sqrt(16.0) == 4.0);
    // strings
    String s = "Привіт, " + "світ" + 1 + 'x' + 2L;
    check("concat", s.equals("Привіт, світ1x2"));
    check("substring", s.substring(8, 12).equals("світ"));
    check("indexOf", s.indexOf("світ") == 8 && s.indexOf('x') == 13);
    check("upper", "abcЖ".toUpperCase().equals("ABCЖ") && "ЖЁ".toLowerCase().equals("жё"));
    check("parse", Integer.parseInt("-1234") == -1234 && Integer.toString(255, 16).equals("ff"));
    check("hash", "hello".hashCode() == 99162322);
    check("intern", new String("ab").intern() == "ab");
    StringBuffer sb = new StringBuffer(); for (int i = 0; i < 100; i++) sb.append(i % 10);
    check("sb", sb.length() == 100 && sb.charAt(55) == '5');
    sb.setLength(3); sb.reverse(); check("sb rev", sb.toString().equals("210"));
    byte[] bs = "Їжак".getBytes(); check("bytes", bs.length == 8 && new String(bs).equals("Їжак"));
    try { check("utf", new String(bs, 0, bs.length, "UTF-8").equals("Їжак")); } catch (Exception e) { check("utf exc", false); }
    // arrays
    int[][] g = new int[3][4]; g[2][3] = 9; check("multi", g[2][3] == 9 && g.length == 3 && g[0].length == 4);
    Object[] os = new String[2];
    try { os[0] = new Integer(1); check("arraystore", false); } catch (ArrayStoreException e) {}
    try { g[3][0] = 1; check("aioobe", false); } catch (ArrayIndexOutOfBoundsException e) { check("aioobe msg", "3".equals(e.getMessage())); }
    char[] cs = new char[5]; System.arraycopy("abcde".toCharArray(), 1, cs, 0, 3); check("arraycopy", cs[2] == 'd');
    // exceptions
    try { Object o = null; o.hashCode(); check("npe", false); } catch (NullPointerException e) {}
    try { int z = 0; z = 5 / z; check("div0", false); } catch (ArithmeticException e) {}
    try { Object o = "x"; Integer i = (Integer) o; check("cce", false); } catch (ClassCastException e) {}
    int fin = 0;
    try { try { throw new IllegalStateException("boom"); } finally { fin = 1; } } catch (RuntimeException e) { check("rethrow", e.getMessage().equals("boom") && fin == 1); }
    // switch
    int sw = 0;
    for (int i = -1; i < 12; i++) { switch (i) { case 0: sw += 1; break; case 1: case 2: sw += 10; break; case 10: sw += 100; break; default: sw += 1000; } }
    check("tableswitch", sw == 1 + 20 + 100 + 1000 * 9);
    switch (100000) { case 5: check("lookup", false); break; case 100000: break; default: check("lookup2", false); }
    // objects
    Shape sh = new Sq(5); check("iface", sh.area() == 25 && sh.toString().equals("Sq5"));
    check("abstract", new Kid().hello().equals("hi kid"));
    check("instanceof", sh instanceof Shape && !(sh instanceof Runnable) && new int[1] instanceof Object);
    check("getClass", sh.getClass().getName().equals("T1$Sq"));
    // collections
    Vector v = new Vector(); for (int i = 0; i < 50; i++) v.addElement(new Integer(i));
    v.removeElementAt(10); check("vector", v.size() == 49 && ((Integer) v.elementAt(10)).intValue() == 11);
    Hashtable h = new Hashtable(); for (int i = 0; i < 200; i++) h.put("k" + i, new Integer(i));
    check("hashtable", h.size() == 200 && ((Integer) h.get("k123")).intValue() == 123);
    int cnt = 0; for (Enumeration e = h.keys(); e.hasMoreElements(); e.nextElement()) cnt++; check("enum", cnt == 200);
    Random r = new Random(42); check("random", r.nextInt() == -1170105035);
    // threads
    Thread[] ts = new Thread[4];
    for (int i = 0; i < 4; i++) { ts[i] = new Thread(new Runnable() { public void run() { for (int k = 0; k < 1000; k++) synchronized (lock) { counter++; } } }); ts[i].start(); }
    for (int i = 0; i < 4; i++) try { ts[i].join(); } catch (InterruptedException e) {}
    check("threads", counter == 4000);
    final int[] box = new int[1];
    Thread w = new Thread() { public void run() { synchronized (lock) { box[0] = 1; lock.notifyAll(); } } };
    synchronized (lock) { w.start(); try { while (box[0] == 0) lock.wait(); } catch (InterruptedException e) {} }
    check("wait/notify", box[0] == 1);
    long t0 = System.currentTimeMillis(); try { Thread.sleep(50); } catch (InterruptedException e) {} check("sleep", System.currentTimeMillis() - t0 >= 50);
    // gc pressure
    for (int i = 0; i < 20000; i++) { byte[] junk = new byte[1000]; junk[0] = 1; }
    check("gc", Runtime.getRuntime().freeMemory() > 0);
    // deep recursion
    check("recursion", fib(20) == 6765);
    try { inf(0); } catch (StackOverflowError e) { check("so", true); }
    System.out.println(fails == 0 ? "ALL OK" : ("FAILS: " + fails));
  }
  static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
  static int inf(int n) { return inf(n + 1) + 1; }
}
