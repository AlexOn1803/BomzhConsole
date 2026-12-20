package java.util;
public class Timer {
  private final Vector tasks = new Vector();
  private boolean dead;
  private final Thread th;
  public Timer() {
    th = new Thread(new Runnable() { public void run() { loop(); } });
    th.start();
  }
  private void loop() {
    while (true) {
      TimerTask due = null; long wait = 1000;
      synchronized (tasks) {
        if (dead) return;
        long now = System.currentTimeMillis();
        for (int i = 0; i < tasks.size(); i++) {
          TimerTask t = (TimerTask) tasks.elementAt(i);
          if (t.cancelled) { tasks.removeElementAt(i--); continue; }
          long w = t.next - now;
          if (w <= 0) { due = t; break; }
          if (w < wait) wait = w;
        }
        if (due != null) {
          if (due.period > 0) due.next = due.fixedRate ? due.next + due.period : System.currentTimeMillis() + due.period;
          else { tasks.removeElement(due); due.cancelled = true; }
        }
      }
      if (due != null) { try { due.run(); } catch (Throwable e) { e.printStackTrace(); } }
      else { try { synchronized (tasks) { tasks.wait(wait); } } catch (InterruptedException e) {} }
    }
  }
  private void add(TimerTask t, long delay, long period, boolean fixed) {
    if (delay < 0 || t.scheduled) throw new IllegalStateException();
    t.scheduled = true; t.next = System.currentTimeMillis() + delay; t.period = period; t.fixedRate = fixed;
    synchronized (tasks) { tasks.addElement(t); tasks.notifyAll(); }
  }
  public void schedule(TimerTask t, long delay) { add(t, delay, 0, false); }
  public void schedule(TimerTask t, long delay, long period) { add(t, delay, period, false); }
  public void schedule(TimerTask t, Date d) { add(t, Math.max(0, d.getTime() - System.currentTimeMillis()), 0, false); }
  public void scheduleAtFixedRate(TimerTask t, long delay, long period) { add(t, delay, period, true); }
  public void cancel() { synchronized (tasks) { dead = true; tasks.removeAllElements(); tasks.notifyAll(); } }
}
