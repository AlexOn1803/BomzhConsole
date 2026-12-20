package java.lang;
import java.io.PrintStream;
public final class System {
  public static final PrintStream out = new PrintStream(null), err = out;
  public static native long currentTimeMillis();
  public static native void arraycopy(Object src, int sp, Object dst, int dp, int len);
  public static native int identityHashCode(Object o);
  public static native String getProperty(String key);
  public static void gc() { Runtime.getRuntime().gc(); }
  public static void exit(int code) { Runtime.getRuntime().exit(code); }
}
