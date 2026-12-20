package javax.microedition.media;
// Sound: MIDI/WAV are accepted but silent for now (the console has a piezo). playTone works.
public final class Manager {
  public static final String TONE_DEVICE_LOCATOR = "device://tone", MIDI_DEVICE_LOCATOR = "device://midi";
  public static String[] getSupportedContentTypes(String p) { return new String[] { "audio/midi", "audio/x-wav", "audio/x-tone-seq" }; }
  public static String[] getSupportedProtocols(String c) { return new String[] { "device" }; }
  public static Player createPlayer(String locator) throws java.io.IOException, MediaException { return new Silent("audio/x-tone-seq"); }
  public static Player createPlayer(java.io.InputStream in, String type) throws java.io.IOException, MediaException { return new Silent(type); }
  public static void playTone(int note, int dur, int vol) throws MediaException {
    if (note < 0 || note > 127) throw new IllegalArgumentException();
    bz.Native.tone((int) (440.0 * Math.pow(2, (note - 69) / 12.0)), dur);
  }
  static final class Silent implements Player, javax.microedition.media.control.VolumeControl, javax.microedition.media.control.ToneControl {
    int state = UNREALIZED, level = 100; boolean mute; final String type; final java.util.Vector ls = new java.util.Vector();
    Silent(String t) { type = t; }
    private void fire(String e) { for (int i = 0; i < ls.size(); i++) ((PlayerListener) ls.elementAt(i)).playerUpdate(this, e, null); }
    public void realize() { if (state < REALIZED) state = REALIZED; }
    public void prefetch() { realize(); if (state < PREFETCHED) state = PREFETCHED; }
    public void start() { prefetch(); state = STARTED; fire(PlayerListener.STARTED); state = PREFETCHED; fire(PlayerListener.END_OF_MEDIA); }
    public void stop() { if (state == STARTED) state = PREFETCHED; }
    public void deallocate() { if (state > REALIZED) state = REALIZED; }
    public void close() { state = CLOSED; fire(PlayerListener.CLOSED); }
    public long setMediaTime(long t) { return 0; }
    public long getMediaTime() { return 0; }
    public int getState() { return state; }
    public long getDuration() { return 0; }
    public String getContentType() { return type; }
    public void setLoopCount(int c) {}
    public void addPlayerListener(PlayerListener l) { if (l != null) ls.addElement(l); }
    public void removePlayerListener(PlayerListener l) { ls.removeElement(l); }
    public Control[] getControls() { return new Control[] { this }; }
    public Control getControl(String t) { return (t.endsWith("VolumeControl") || t.endsWith("ToneControl")) ? this : null; }
    public void setMute(boolean m) { mute = m; } public boolean isMuted() { return mute; }
    public int setLevel(int l) { level = Math.max(0, Math.min(100, l)); return level; } public int getLevel() { return level; }
    public void setSequence(byte[] s) {}
  }
}
