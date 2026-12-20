package java.io;
public abstract class Reader {
  public int read() throws IOException { char[] c = new char[1]; return read(c, 0, 1) < 0 ? -1 : c[0]; }
  public int read(char[] c) throws IOException { return read(c, 0, c.length); }
  public abstract int read(char[] c, int o, int l) throws IOException;
  public long skip(long n) throws IOException { long i = 0; while (i < n && read() >= 0) i++; return i; }
  public boolean ready() throws IOException { return false; }
  public abstract void close() throws IOException;
}
