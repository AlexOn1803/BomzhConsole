package java.io;
public class PrintStream extends OutputStream {
  public PrintStream(OutputStream o) {}
  private static native void print0(String s);
  public void write(int b) { print0(String.valueOf((char) (b & 0xff))); }
  public void print(String s) { print0(s == null ? "null" : s); }
  public void print(Object o) { print(String.valueOf(o)); }
  public void print(int i) { print(String.valueOf(i)); } public void print(long l) { print(String.valueOf(l)); }
  public void print(char c) { print(String.valueOf(c)); } public void print(boolean b) { print(String.valueOf(b)); }
  public void print(char[] c) { print(new String(c)); } public void print(float f) { print(String.valueOf(f)); } public void print(double d) { print(String.valueOf(d)); }
  public void println() { print("\n"); }
  public void println(String s) { print(s); println(); } public void println(Object o) { print(o); println(); }
  public void println(int i) { print(i); println(); } public void println(long l) { print(l); println(); } public void println(char c) { print(c); println(); }
  public void println(boolean b) { print(b); println(); } public void println(char[] c) { print(c); println(); } public void println(float f) { print(f); println(); } public void println(double d) { print(d); println(); }
  public boolean checkError() { return false; }
}
