package java.util;
public abstract class TimeZone {
  public static TimeZone getDefault() { return new TimeZone() {}; }
  public static TimeZone getTimeZone(String id) { return getDefault(); }
  public String getID() { return "GMT"; }
  public int getRawOffset() { return 0; }
}
