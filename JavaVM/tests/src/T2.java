public class T2 implements Runnable {
  public void run() {
    System.out.println("x=" + (1.0/3) + " " + Long.MAX_VALUE + " " + Integer.MIN_VALUE + " " + (char)1046 + " " + 1e20 + " " + 0.001f);
    long s = 0; for (int i = 0; i < 3000000; i++) s += i % 7; System.out.println("loop " + s);
    String str = ""; for (int i = 0; i < 2000; i++) str = str + "a"; System.out.println("len " + str.length() + " free " + Runtime.getRuntime().freeMemory());
    new Throwable("trace test").printStackTrace();
    throw new RuntimeException("uncaught here");
  }
}
