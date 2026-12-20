package java.lang;
public class StringIndexOutOfBoundsException extends IndexOutOfBoundsException {
  public StringIndexOutOfBoundsException() { super(); }
  public StringIndexOutOfBoundsException(String s) { super(s); }
  public StringIndexOutOfBoundsException(int i) { super("Index out of range: " + i); }
}
