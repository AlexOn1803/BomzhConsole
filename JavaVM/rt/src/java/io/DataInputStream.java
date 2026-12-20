package java.io;
public class DataInputStream extends InputStream implements DataInput {
  protected InputStream in;
  public DataInputStream(InputStream i) { in = i; }
  public int read() throws IOException { return in.read(); }
  public final int read(byte[] b) throws IOException { return in.read(b, 0, b.length); }
  public final int read(byte[] b, int o, int l) throws IOException { return in.read(b, o, l); }
  public final void readFully(byte[] b) throws IOException { readFully(b, 0, b.length); }
  public final void readFully(byte[] b, int o, int l) throws IOException { int n = 0; while (n < l) { int c = in.read(b, o + n, l - n); if (c < 0) throw new EOFException(); n += c; } }
  public final int skipBytes(int n) throws IOException { int t = 0; while (t < n) { long s = in.skip(n - t); if (s <= 0) break; t += s; } return t; }
  public long skip(long n) throws IOException { return in.skip(n); }
  private int r() throws IOException { int c = in.read(); if (c < 0) throw new EOFException(); return c; }
  public final boolean readBoolean() throws IOException { return r() != 0; }
  public final byte readByte() throws IOException { return (byte) r(); }
  public final int readUnsignedByte() throws IOException { return r(); }
  public final short readShort() throws IOException { return (short) ((r() << 8) | r()); }
  public final int readUnsignedShort() throws IOException { return (r() << 8) | r(); }
  public final char readChar() throws IOException { return (char) ((r() << 8) | r()); }
  public final int readInt() throws IOException { return (r() << 24) | (r() << 16) | (r() << 8) | r(); }
  public final long readLong() throws IOException { return ((long) readInt() << 32) | (readInt() & 0xffffffffL); }
  public final float readFloat() throws IOException { return Float.intBitsToFloat(readInt()); }
  public final double readDouble() throws IOException { return Double.longBitsToDouble(readLong()); }
  public final String readUTF() throws IOException { return readUTF(this); }
  public static final String readUTF(DataInput in) throws IOException {
    int n = in.readUnsignedShort();
    byte[] b = new byte[n]; in.readFully(b);
    char[] c = new char[n]; int k = 0;
    for (int i = 0; i < n; ) {
      int x = b[i] & 0xff;
      if (x < 0x80) { c[k++] = (char) x; i++; }
      else if ((x & 0xe0) == 0xc0) { if (i + 1 >= n) throw new UTFDataFormatException(); c[k++] = (char) (((x & 0x1f) << 6) | (b[i + 1] & 0x3f)); i += 2; }
      else { if (i + 2 >= n) throw new UTFDataFormatException(); c[k++] = (char) (((x & 0x0f) << 12) | ((b[i + 1] & 0x3f) << 6) | (b[i + 2] & 0x3f)); i += 3; }
    }
    return new String(c, 0, k);
  }
  public int available() throws IOException { return in.available(); }
  public void close() throws IOException { in.close(); }
  public synchronized void mark(int l) { in.mark(l); }
  public synchronized void reset() throws IOException { in.reset(); }
  public boolean markSupported() { return in.markSupported(); }
}
