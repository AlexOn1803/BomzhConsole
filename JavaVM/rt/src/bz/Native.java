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
  // MIDI playback (software synthesizer on the console)
  public static native int midiLoad(byte[] data);
  public static native void midiFree(int h);
  public static native void midiPlay(int h, int loops);
  public static native void midiStop(int h);
  public static native boolean midiPlaying(int h);
  public static native void midiVolume(int h, int v);
  public static native int midiDuration(int h);
  public static native int midiPosition(int h);
}
