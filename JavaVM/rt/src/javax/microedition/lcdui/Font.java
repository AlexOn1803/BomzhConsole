package javax.microedition.lcdui;
public final class Font {
  public static final int FACE_SYSTEM = 0, FACE_MONOSPACE = 32, FACE_PROPORTIONAL = 64, STYLE_PLAIN = 0, STYLE_BOLD = 1, STYLE_ITALIC = 2, STYLE_UNDERLINED = 4,
    SIZE_SMALL = 8, SIZE_MEDIUM = 0, SIZE_LARGE = 16, FONT_STATIC_TEXT = 0, FONT_INPUT_TEXT = 1;
  private final int face, style, size;
  private Font(int f, int st, int sz) { face = f; style = st; size = sz; }
  private static Font def;
  public static Font getDefaultFont() { if (def == null) def = new Font(0, 0, 0); return def; }
  public static Font getFont(int spec) { return getDefaultFont(); }
  public static Font getFont(int f, int st, int sz) { return new Font(f, st, sz); }
  int id() { return (size == SIZE_SMALL ? 0 : size == SIZE_LARGE ? 2 : 1) * 2 + ((style & STYLE_BOLD) != 0 ? 1 : 0); }
  public int getFace() { return face; } public int getStyle() { return style; } public int getSize() { return size; }
  public boolean isPlain() { return style == 0; } public boolean isBold() { return (style & 1) != 0; } public boolean isItalic() { return (style & 2) != 0; } public boolean isUnderlined() { return (style & 4) != 0; }
  static native int height0(int id);
  static native int baseline0(int id);
  static native int width0(int id, String s);
  public int getHeight() { return height0(id()); }
  public int getBaselinePosition() { return baseline0(id()); }
  public int stringWidth(String s) { return width0(id(), s); }
  public int substringWidth(String s, int o, int l) { return width0(id(), s.substring(o, o + l)); }
  public int charWidth(char c) { return width0(id(), String.valueOf(c)); }
  public int charsWidth(char[] c, int o, int l) { return width0(id(), new String(c, o, l)); }
}
