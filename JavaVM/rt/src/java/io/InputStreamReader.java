package java.io;
public class InputStreamReader extends Reader {
  private final InputStream in; private final boolean utf8;
  public InputStreamReader(InputStream i) { in = i; utf8 = true; }
  public InputStreamReader(InputStream i, String enc) throws UnsupportedEncodingException { in = i; utf8 = enc == null || enc.toUpperCase().startsWith("UTF"); }
  public int read(char[] c, int o, int l) throws IOException {
    int n = 0;
    while (n < l) {
      int b = in.read(); if (b < 0) break;
      if (utf8 && b >= 0xc0) {
        if (b < 0xe0) b = ((b & 0x1f) << 6) | (in.read() & 0x3f);
        else b = ((b & 0x0f) << 12) | ((in.read() & 0x3f) << 6) | (in.read() & 0x3f);
      }
      c[o + n++] = (char) b;
    }
    return n == 0 && l > 0 ? -1 : n;
  }
  public void close() throws IOException { in.close(); }
}
