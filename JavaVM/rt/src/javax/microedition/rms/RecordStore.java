package javax.microedition.rms;
import java.util.Vector;
// Records live in memory and are written to "<name>.rms" by the VM (native save/load) on every change.
public class RecordStore {
  public static final int AUTHMODE_PRIVATE = 0, AUTHMODE_ANY = 1;
  private static final java.util.Hashtable open = new java.util.Hashtable();
  private final String name; private Vector recs = new Vector(); private int nextId = 1, version, refs; private long modified;
  private final Vector listeners = new Vector();
  private RecordStore(String n) { name = n; }
  static native byte[] load0(String name);
  static native boolean save0(String name, byte[] data);
  static native boolean delete0(String name);
  static native String[] list0();
  public static synchronized RecordStore openRecordStore(String name, boolean create) throws RecordStoreException {
    RecordStore rs = (RecordStore) open.get(name);
    if (rs == null) {
      byte[] b = load0(name);
      if (b == null && !create) throw new RecordStoreNotFoundException(name);
      rs = new RecordStore(name);
      if (b != null) rs.parse(b); else rs.save();
      open.put(name, rs);
    }
    rs.refs++;
    return rs;
  }
  public static RecordStore openRecordStore(String n, boolean c, int a, boolean w) throws RecordStoreException { return openRecordStore(n, c); }
  public static RecordStore openRecordStore(String n, String vendor, String suite) throws RecordStoreException { return openRecordStore(n, false); }
  public static synchronized void deleteRecordStore(String name) throws RecordStoreException {
    RecordStore rs = (RecordStore) open.get(name);
    if (rs != null && rs.refs > 0) throw new RecordStoreException("open");
    if (!delete0(name)) throw new RecordStoreNotFoundException(name);
  }
  public static String[] listRecordStores() { String[] l = list0(); return l == null || l.length == 0 ? null : l; }
  private void parse(byte[] b) {
    try {
      java.io.DataInputStream in = new java.io.DataInputStream(new java.io.ByteArrayInputStream(b));
      nextId = in.readInt(); version = in.readInt(); int n = in.readInt();
      for (int i = 0; i < n; i++) { int id = in.readInt(); int len = in.readInt(); byte[] d = null; if (len >= 0) { d = new byte[len]; in.readFully(d); } recs.addElement(new Object[] { new Integer(id), d }); }
    } catch (java.io.IOException e) {}
  }
  private void save() throws RecordStoreException {
    try {
      java.io.ByteArrayOutputStream bo = new java.io.ByteArrayOutputStream();
      java.io.DataOutputStream o = new java.io.DataOutputStream(bo);
      o.writeInt(nextId); o.writeInt(version); o.writeInt(recs.size());
      for (int i = 0; i < recs.size(); i++) { Object[] r = (Object[]) recs.elementAt(i); byte[] d = (byte[]) r[1]; o.writeInt(((Integer) r[0]).intValue()); o.writeInt(d == null ? -1 : d.length); if (d != null) o.write(d); }
      if (!save0(name, bo.toByteArray())) throw new RecordStoreFullException();
    } catch (java.io.IOException e) { throw new RecordStoreException(e.getMessage()); }
    version++; modified = System.currentTimeMillis();
  }
  private void check() throws RecordStoreNotOpenException { if (refs <= 0) throw new RecordStoreNotOpenException(); }
  private Object[] find(int id) throws InvalidRecordIDException {
    for (int i = 0; i < recs.size(); i++) { Object[] r = (Object[]) recs.elementAt(i); if (((Integer) r[0]).intValue() == id) return r; }
    throw new InvalidRecordIDException();
  }
  public synchronized void closeRecordStore() throws RecordStoreException { check(); if (--refs == 0) { open.remove(name); listeners.removeAllElements(); } }
  public String getName() throws RecordStoreNotOpenException { check(); return name; }
  public int getVersion() throws RecordStoreNotOpenException { check(); return version; }
  public int getNumRecords() throws RecordStoreNotOpenException { check(); return recs.size(); }
  public int getSize() throws RecordStoreNotOpenException { check(); int s = 0; for (int i = 0; i < recs.size(); i++) { byte[] d = (byte[]) ((Object[]) recs.elementAt(i))[1]; s += 8 + (d == null ? 0 : d.length); } return s; }
  public int getSizeAvailable() throws RecordStoreNotOpenException { check(); return 256 * 1024; }
  public long getLastModified() throws RecordStoreNotOpenException { check(); return modified; }
  public int getNextRecordID() throws RecordStoreException { check(); return nextId; }
  public void addRecordListener(RecordListener l) { if (!listeners.contains(l)) listeners.addElement(l); }
  public void removeRecordListener(RecordListener l) { listeners.removeElement(l); }
  public synchronized int addRecord(byte[] d, int off, int len) throws RecordStoreException {
    check(); byte[] c = new byte[len]; if (d != null) System.arraycopy(d, off, c, 0, len);
    int id = nextId++; recs.addElement(new Object[] { new Integer(id), c }); save();
    for (int i = 0; i < listeners.size(); i++) ((RecordListener) listeners.elementAt(i)).recordAdded(this, id);
    return id;
  }
  public synchronized void deleteRecord(int id) throws RecordStoreException {
    check(); recs.removeElement(find(id)); save();
    for (int i = 0; i < listeners.size(); i++) ((RecordListener) listeners.elementAt(i)).recordDeleted(this, id);
  }
  public synchronized int getRecordSize(int id) throws RecordStoreException { check(); byte[] d = (byte[]) find(id)[1]; return d == null ? 0 : d.length; }
  public synchronized int getRecord(int id, byte[] buf, int off) throws RecordStoreException {
    check(); byte[] d = (byte[]) find(id)[1]; if (d == null) return 0;
    if (buf.length - off < d.length) throw new ArrayIndexOutOfBoundsException();
    System.arraycopy(d, 0, buf, off, d.length); return d.length;
  }
  public synchronized byte[] getRecord(int id) throws RecordStoreException {
    check(); byte[] d = (byte[]) find(id)[1]; if (d == null || d.length == 0) return null;
    byte[] c = new byte[d.length]; System.arraycopy(d, 0, c, 0, d.length); return c;
  }
  public synchronized void setRecord(int id, byte[] d, int off, int len) throws RecordStoreException {
    check(); Object[] r = find(id); byte[] c = new byte[len]; if (d != null) System.arraycopy(d, off, c, 0, len); r[1] = c; save();
    for (int i = 0; i < listeners.size(); i++) ((RecordListener) listeners.elementAt(i)).recordChanged(this, id);
  }
  public synchronized RecordEnumeration enumerateRecords(RecordFilter f, RecordComparator c, boolean keep) throws RecordStoreNotOpenException {
    check();
    Vector ids = new Vector();
    for (int i = 0; i < recs.size(); i++) {
      Object[] r = (Object[]) recs.elementAt(i);
      if (f != null && !f.matches((byte[]) r[1])) continue;
      int at = ids.size();
      if (c != null) { at = 0; while (at < ids.size() && c.compare((byte[]) ((Object[]) ids.elementAt(at))[1], (byte[]) r[1]) != RecordComparator.FOLLOWS) at++; }
      ids.insertElementAt(r, at);
    }
    return new Enum(this, ids);
  }
  static class Enum implements RecordEnumeration {
    final RecordStore rs; final Vector v; int pos = -1;
    Enum(RecordStore s, Vector x) { rs = s; v = x; }
    public int numRecords() { return v.size(); }
    public boolean hasNextElement() { return pos + 1 < v.size(); }
    public boolean hasPreviousElement() { return pos > 0; }
    public int nextRecordId() throws InvalidRecordIDException { if (!hasNextElement()) throw new InvalidRecordIDException(); return ((Integer) ((Object[]) v.elementAt(++pos))[0]).intValue(); }
    public int previousRecordId() throws InvalidRecordIDException { if (pos <= 0) throw new InvalidRecordIDException(); return ((Integer) ((Object[]) v.elementAt(--pos))[0]).intValue(); }
    public byte[] nextRecord() throws RecordStoreException { return rs.getRecord(nextRecordId()); }
    public byte[] previousRecord() throws RecordStoreException { return rs.getRecord(previousRecordId()); }
    public void reset() { pos = -1; }
    public void rebuild() {}
    public void keepUpdated(boolean k) {}
    public boolean isKeptUpdated() { return false; }
    public void destroy() {}
  }
}
