package java.lang;
public class Throwable {
  private String message;
  private Object trace;   // filled in by the VM
  public Throwable() { fillInStackTrace(); }
  public Throwable(String s) { message = s; fillInStackTrace(); }
  private native void fillInStackTrace();
  public String getMessage() { return message; }
  public String toString() { String n = getClass().getName(); return message == null ? n : n + ": " + message; }
  public native void printStackTrace();
}
