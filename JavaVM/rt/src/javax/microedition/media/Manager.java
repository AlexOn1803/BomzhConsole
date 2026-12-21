package javax.microedition.media;
import java.util.Vector;
// MIDI files play through the console synthesizer; other formats (WAV, AMR, ...) are accepted but stay silent.
public final class Manager {
  public static final String TONE_DEVICE_LOCATOR = "device://tone", MIDI_DEVICE_LOCATOR = "device://midi";
  public static String[] getSupportedContentTypes(String p) { return new String[] { "audio/midi", "audio/x-wav", "audio/x-tone-seq" }; }
  public static String[] getSupportedProtocols(String c) { return new String[] { "device" }; }
  public static Player createPlayer(String locator) throws java.io.IOException, MediaException { return new Midi(null, "audio/x-tone-seq"); }
  public static Player createPlayer(java.io.InputStream in, String type) throws java.io.IOException, MediaException {
    if (in == null) throw new IllegalArgumentException();
    java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream(4096);
    byte[] b = new byte[2048]; int n;
    while ((n = in.read(b)) > 0) o.write(b, 0, n);
    byte[] d = o.toByteArray();
    boolean midi = d.length > 14 && d[0] == 'M' && d[1] == 'T' && d[2] == 'h' && d[3] == 'd';
    return new Midi(midi ? d : null, type == null ? (midi ? "audio/midi" : "audio/unknown") : type);
  }
  public static void playTone(int note, int dur, int vol) throws MediaException {
    if (note < 0 || note > 127) throw new IllegalArgumentException();
    bz.Native.tone((int) (440.0 * Math.pow(2, (note - 69) / 12.0)), dur);
  }

  // started players are watched by one helper thread that reports END_OF_MEDIA
  static final Vector active = new Vector();
  static Thread watcher;
  static void watch(Midi p) {
    synchronized (active) {
      if (!active.contains(p)) active.addElement(p);
      if (watcher == null) {
        watcher = new Thread(new Runnable() { public void run() { watchLoop(); } });
        watcher.start();
      }
    }
  }
  static void watchLoop() {
    while (true) {
      try { Thread.sleep(100); } catch (InterruptedException e) {}
      Midi done = null;
      synchronized (active) {
        if (active.size() == 0) { watcher = null; return; }
        for (int i = 0; i < active.size(); i++) {
          Midi p = (Midi) active.elementAt(i);
          if (p.state != Player.STARTED) { active.removeElementAt(i--); continue; }
          if (!bz.Native.midiPlaying(p.h)) { active.removeElementAt(i); done = p; break; }
        }
      }
      if (done != null) { done.state = Player.PREFETCHED; done.fire(PlayerListener.END_OF_MEDIA, new Long(done.getDuration())); }
    }
  }

  static final class Midi implements Player, javax.microedition.media.control.VolumeControl, javax.microedition.media.control.ToneControl {
    int state = UNREALIZED, level = 100, loops = 1, h; boolean mute; final String type; byte[] data;
    final Vector ls = new Vector();
    Midi(byte[] d, String t) { data = d; type = t; }
    void fire(String e, Object d) {
      for (int i = 0; i < ls.size(); i++) {
        try { ((PlayerListener) ls.elementAt(i)).playerUpdate(this, e, d); } catch (Throwable t) { t.printStackTrace(); }
      }
    }
    private void check() { if (state == CLOSED) throw new IllegalStateException(); }
    public void realize() { check(); if (state < REALIZED) state = REALIZED; }
    public void prefetch() {
      realize();
      if (state < PREFETCHED) {
        if (data != null && h == 0) { h = bz.Native.midiLoad(data); bz.Native.midiVolume(h, mute ? 0 : level); }
        state = PREFETCHED;
      }
    }
    public void start() {
      prefetch();
      if (state == STARTED) return;
      state = STARTED;
      fire(PlayerListener.STARTED, new Long(getMediaTime()));
      if (h != 0) { bz.Native.midiPlay(h, loops); watch(this); }
      else { state = PREFETCHED; fire(PlayerListener.END_OF_MEDIA, new Long(0)); }
    }
    public void stop() { check(); if (state == STARTED) { if (h != 0) bz.Native.midiStop(h); state = PREFETCHED; fire(PlayerListener.STOPPED, new Long(getMediaTime())); } }
    public void deallocate() { check(); if (state == STARTED) stop(); if (state > REALIZED) { if (h != 0) { bz.Native.midiFree(h); h = 0; } state = REALIZED; } }
    public void close() { if (state == CLOSED) return; if (h != 0) { bz.Native.midiStop(h); bz.Native.midiFree(h); h = 0; } state = CLOSED; data = null; fire(PlayerListener.CLOSED, null); }
    public long setMediaTime(long t) { check(); if (t <= 0 && h != 0 && state == STARTED) bz.Native.midiPlay(h, loops); return 0; }
    public long getMediaTime() { return h != 0 ? bz.Native.midiPosition(h) * 1000L : 0; }
    public int getState() { return state; }
    public long getDuration() { return h != 0 ? bz.Native.midiDuration(h) * 1000L : (data == null ? 0 : TIME_UNKNOWN); }
    public String getContentType() { return type; }
    public void setLoopCount(int c) { if (c == 0) throw new IllegalArgumentException(); loops = c; }
    public void addPlayerListener(PlayerListener l) { if (l != null && !ls.contains(l)) ls.addElement(l); }
    public void removePlayerListener(PlayerListener l) { ls.removeElement(l); }
    public Control[] getControls() { return new Control[] { this }; }
    public Control getControl(String t) { return (t.endsWith("VolumeControl") || t.endsWith("ToneControl")) ? this : null; }
    public void setMute(boolean m) { mute = m; if (h != 0) bz.Native.midiVolume(h, m ? 0 : level); }
    public boolean isMuted() { return mute; }
    public int setLevel(int l) { level = Math.max(0, Math.min(100, l)); if (h != 0 && !mute) bz.Native.midiVolume(h, level); return level; }
    public int getLevel() { return level; }
    public void setSequence(byte[] s) {}
  }
}
