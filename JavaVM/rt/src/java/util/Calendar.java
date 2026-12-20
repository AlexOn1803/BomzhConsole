package java.util;
public abstract class Calendar {
  public static final int YEAR = 1, MONTH = 2, DATE = 5, DAY_OF_MONTH = 5, DAY_OF_WEEK = 7, AM_PM = 9, HOUR = 10, HOUR_OF_DAY = 11, MINUTE = 12, SECOND = 13, MILLISECOND = 14;
  protected long time; protected int[] fields = new int[15];
  public static Calendar getInstance() { Calendar c = new Calendar() {}; c.setTime(new Date()); return c; }
  public static Calendar getInstance(TimeZone z) { return getInstance(); }
  public final Date getTime() { return new Date(time); }
  public final void setTime(Date d) {
    time = d.getTime();
    long days = time / 86400000L, ms = time % 86400000L;
    fields[HOUR_OF_DAY] = (int) (ms / 3600000); fields[HOUR] = fields[HOUR_OF_DAY] % 12; fields[AM_PM] = fields[HOUR_OF_DAY] / 12;
    fields[MINUTE] = (int) (ms / 60000 % 60); fields[SECOND] = (int) (ms / 1000 % 60); fields[MILLISECOND] = (int) (ms % 1000);
    fields[DAY_OF_WEEK] = (int) ((days + 4) % 7) + 1;
    long z = days + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int d2 = (int) (doy - (153 * mp + 2) / 5 + 1), m = (int) (mp < 10 ? mp + 3 : mp - 9);
    fields[YEAR] = (int) (m <= 2 ? y + 1 : y); fields[MONTH] = m - 1; fields[DATE] = d2;
  }
  public final int get(int f) { return fields[f]; }
  public final void set(int f, int v) { fields[f] = v; }
}
