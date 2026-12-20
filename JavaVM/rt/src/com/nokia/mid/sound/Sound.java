package com.nokia.mid.sound;
public class Sound {
  public static final int FORMAT_TONE = 1, FORMAT_WAV = 5, SOUND_PLAYING = 0, SOUND_STOPPED = 1, SOUND_UNINITIALIZED = 3;
  int freq; long dur; int state = SOUND_STOPPED; SoundListener l;
  public Sound(int f, long d) { init(f, d); }
  public Sound(byte[] data, int type) { init(data, type); }
  public void init(int f, long d) { freq = f; dur = d; }
  public void init(byte[] data, int type) { freq = 0; }
  public void play(int loop) { if (freq > 0) bz.Native.tone(freq, (int) dur); }
  public void stop() {}
  public void release() {}
  public void resume() {}
  public int getState() { return state; }
  public int getGain() { return 255; }
  public void setGain(int g) {}
  public static int getConcurrentSoundCount(int t) { return 1; }
  public static int[] getSupportedFormats() { return new int[] { FORMAT_TONE }; }
  public void setSoundListener(SoundListener x) { l = x; }
}
