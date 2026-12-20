package java.lang;
public final class Character {
  public static final char MIN_VALUE = 0, MAX_VALUE = 0xffff; public static final int MIN_RADIX = 2, MAX_RADIX = 36;
  private final char v;
  public Character(char c) { v = c; }
  public char charValue() { return v; }
  public int hashCode() { return v; }
  public boolean equals(Object o) { return o instanceof Character && ((Character) o).v == v; }
  public String toString() { return String.valueOf(v); }
  public static boolean isLowerCase(char c) { return c != toUpperCase(c) || (c >= 'a' && c <= 'z'); }
  public static boolean isUpperCase(char c) { return c != toLowerCase(c) || (c >= 'A' && c <= 'Z'); }
  public static boolean isDigit(char c) { return c >= '0' && c <= '9'; }
  public static boolean isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0xC0; }
  public static boolean isLetterOrDigit(char c) { return isLetter(c) || isDigit(c); }
  public static boolean isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
  public static boolean isWhitespace(char c) { return isSpace(c); }
  public static char toLowerCase(char c) {
    if (c >= 'A' && c <= 'Z') return (char) (c + 32);
    if (c >= 0x410 && c <= 0x42F) return (char) (c + 32);       // Cyrillic А-Я
    if (c >= 0x400 && c <= 0x40F) return (char) (c + 80);       // Ѐ-Џ (Є, І, Ї …)
    if (c == 0x490) return 0x491;                                // Ґ
    return c;
  }
  public static char toUpperCase(char c) {
    if (c >= 'a' && c <= 'z') return (char) (c - 32);
    if (c >= 0x430 && c <= 0x44F) return (char) (c - 32);
    if (c >= 0x450 && c <= 0x45F) return (char) (c - 80);
    if (c == 0x491) return 0x490;
    return c;
  }
  public static int digit(char c, int r) {
    int d = -1;
    if (c >= '0' && c <= '9') d = c - '0'; else if (c >= 'a' && c <= 'z') d = c - 'a' + 10; else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
    return d < r ? d : -1;
  }
  public static char forDigit(int d, int r) { if (d < 0 || d >= r) return 0; return (char) (d < 10 ? '0' + d : 'a' + d - 10); }
}
