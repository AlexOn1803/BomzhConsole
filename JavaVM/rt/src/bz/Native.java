package bz;
// Bridge to the console: events, screen, storage. Implemented by the VM.
public final class Native {
  public static final int SCREEN_W = 240, SCREEN_H = 320;
  /** waits up to ms for an input event; returns 0 or (pressed ? 0x10000 : 0x20000) | keyCode & 0xffff */
  public static native int waitEvent(int ms);
  /** shows image id on the display */
  public static native void flush(int imageId);
  public static native void exit();
  public static native String appProperty(String key);
  public static native void vibrate(int ms);
  public static native void tone(int hz, int ms);
}
