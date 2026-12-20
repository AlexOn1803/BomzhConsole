package bz;
public final class TestBoot {
  static void run(String cls) throws Throwable { ((Runnable) Class.forName(cls).newInstance()).run(); }
}
