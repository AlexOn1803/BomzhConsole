package java.lang;
import java.io.InputStream;
import java.io.ByteArrayInputStream;
public final class Class {
  private Class() {}
  public native String getName();
  public String toString() { return (isInterface() ? "interface " : "class ") + getName(); }
  public static native Class forName(String name) throws ClassNotFoundException;
  public native Object newInstance() throws InstantiationException, IllegalAccessException;
  public native boolean isInstance(Object o);
  public native boolean isInterface();
  public native boolean isArray();
  public native boolean isAssignableFrom(Class c);
  private static native byte[] readResource(String name);
  public InputStream getResourceAsStream(String name) {
    if (name == null) return null;
    if (name.length() > 0 && name.charAt(0) == '/') name = name.substring(1);
    else {   // relative to this class's package
      String n = getName();
      int i = n.lastIndexOf('.');
      if (i > 0) name = n.substring(0, i).replace('.', '/') + "/" + name;
    }
    byte[] b = readResource(name);
    return b == null ? null : new ByteArrayInputStream(b);
  }
}
