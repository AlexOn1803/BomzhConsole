// Natives of java.lang / java.io and VM start-up.
#include "vm.h"
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

using namespace vm;
extern const uint8_t* rtJarData; extern size_t rtJarSize;
namespace vm {
void interpInit(); void heapSetOom(Obj* o); extern void* cStackBase;
JThread* threadById(int id);
}
#define NAT(name) static NRes name(JThread* t, slot_t* a, slot_t* r)
#define RET_OBJ(o) do { r[0] = (slot_t)(o); return N_OK; } while (0)

// ---------- Object ----------
NAT(o_getClass) { RET_OBJ(mirrorOf(R(a[0])->cls)); }
NAT(o_hashCode) { r[0] = (uint32_t)((uintptr_t)a[0] >> 3); return N_OK; }
NAT(o_notify) { notify(R(a[0]), false); return N_OK; }
NAT(o_notifyAll) { notify(R(a[0]), true); return N_OK; }
NAT(o_wait) { return wait(t, R(a[0]), getL(a + 1)); }

// ---------- Class ----------
static std::string dotted(const char* n) { std::string s = n; for (char& c : s) if (c == '/') c = '.'; return s; }
NAT(c_getName) { Class* c = classFromMirror(R(a[0])); RET_OBJ(newString(dotted(c->name).c_str())); }
NAT(c_forName) {
  if (!a[0]) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  std::string n = toUtf8(R(a[0])); for (char& c : n) if (c == '.') c = '/';
  Class* c = findClass(n.c_str());
  if (!c) { throwNew(t, "java/lang/ClassNotFoundException", n.c_str()); return N_EXC; }
  RET_OBJ(mirrorOf(c));
}
NAT(c_newInstance) {
  Class* c = classFromMirror(R(a[0]));
  if (c->isArray || (c->access & (ACC_ABSTRACT | ACC_INTERFACE))) { throwNew(t, "java/lang/InstantiationException", c->name); return N_EXC; }
  if (c->state != CS_INITED) {
    // initialise synchronously: run <clinit> chain via a nested scheduler-free approach is not possible,
    // so we require classes created by newInstance to be initialised lazily by their constructor's first static access.
  }
  Method* init = nullptr;
  for (int i = 0; i < c->nmethods; i++) if (!strcmp(c->methods[i].name, "<init>") && !strcmp(c->methods[i].desc, "()V")) init = &c->methods[i];
  if (!init) { throwNew(t, "java/lang/InstantiationException", c->name); return N_EXC; }
  Obj* o = newObject(c);
  if (!o) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  t->deferred = init; t->deferredThis = o;
  RET_OBJ(o);
}
NAT(c_isInstance) { r[0] = instanceOf(R(a[1]), classFromMirror(R(a[0]))); return N_OK; }
NAT(c_isInterface) { r[0] = (classFromMirror(R(a[0]))->access & ACC_INTERFACE) != 0; return N_OK; }
NAT(c_isArray) { r[0] = classFromMirror(R(a[0]))->isArray; return N_OK; }
NAT(c_isAssignableFrom) {
  if (!a[1]) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  r[0] = isSubclass(classFromMirror(R(a[1])), classFromMirror(R(a[0]))); return N_OK;
}
NAT(c_readResource) {
  std::string n = toUtf8(R(a[0]));
  std::vector<uint8_t> d;
  if (!readResource(n.c_str(), d)) RET_OBJ(nullptr);
  Obj* b = newArray('B', (int)d.size());
  if (!b) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  memcpy(adata<uint8_t>(b), d.data(), d.size());
  RET_OBJ(b);
}

// ---------- String ----------
static const uint16_t cp1251[64] = {
  0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
  0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x003F,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
  0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
  0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457};
static bool validUtf8(const uint8_t* s, int n) {
  for (int i = 0; i < n;) {
    uint8_t c = s[i];
    int k = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
    if (k < 0 || i + k >= n + (k ? 0 : 1)) { if (k != 0) return false; }
    for (int j = 1; j <= k; j++) if (i + j >= n || (s[i + j] & 0xc0) != 0x80) return false;
    i += k + 1;
  }
  return true;
}
NAT(s_decode) {
  Obj* b = R(a[0]); int off = I(a[1]), len = I(a[2]);
  if (!b) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  if (off < 0 || len < 0 || off + len > alen(b)) { throwNew(t, "java/lang/StringIndexOutOfBoundsException"); return N_EXC; }
  const uint8_t* s = adata<uint8_t>(b) + off;
  std::string enc = a[3] ? toUtf8(R(a[3])) : "";
  for (char& c : enc) c = (char)toupper(c);
  std::vector<uint16_t> out; out.reserve(len);
  bool utf = enc.find("UTF") != std::string::npos || (enc.empty() && validUtf8(s, len));
  bool latin = enc.find("8859") != std::string::npos || enc == "ASCII" || enc == "US-ASCII";
  if (utf) {
    for (int i = 0; i < len;) {
      uint8_t c = s[i];
      if (c < 0x80) { out.push_back(c); i++; }
      else if ((c & 0xe0) == 0xc0 && i + 1 < len) { out.push_back(((c & 0x1f) << 6) | (s[i + 1] & 0x3f)); i += 2; }
      else if ((c & 0xf0) == 0xe0 && i + 2 < len) { out.push_back(((c & 0x0f) << 12) | ((s[i + 1] & 0x3f) << 6) | (s[i + 2] & 0x3f)); i += 3; }
      else { out.push_back('?'); i++; }
    }
  } else if (latin) { for (int i = 0; i < len; i++) out.push_back(s[i]); }
  else {   // default for Russian phones: windows-1251
    for (int i = 0; i < len; i++) { uint8_t c = s[i]; out.push_back(c < 0x80 ? c : c < 0xc0 ? cp1251[c - 0x80] : 0x410 + (c - 0xc0)); }
  }
  Obj* arr = newArray('C', (int)out.size());
  if (!arr) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  memcpy(adata<uint16_t>(arr), out.data(), out.size() * 2);
  RET_OBJ(arr);
}
NAT(s_encode) {
  Obj* v = R(a[0]); int off = I(a[1]), len = I(a[2]);
  const uint16_t* s = adata<uint16_t>(v) + off;
  std::string enc = a[3] ? toUtf8(R(a[3])) : "";
  for (char& c : enc) c = (char)toupper(c);
  std::string o;
  bool cp = enc.find("1251") != std::string::npos, latin = enc.find("8859") != std::string::npos || enc == "ASCII";
  for (int i = 0; i < len; i++) {
    uint16_t c = s[i];
    if (cp || latin) {
      if (c < 0x80) o += (char)c;
      else if (cp && c >= 0x410 && c <= 0x44f) o += (char)(0xc0 + c - 0x410);
      else if (cp) { int k = -1; for (int j = 0; j < 64; j++) if (cp1251[j] == c) k = j; o += (char)(k >= 0 ? 0x80 + k : '?'); }
      else o += (char)(c < 256 ? c : '?');
    } else {
      if (c < 0x80) o += (char)c;
      else if (c < 0x800) { o += (char)(0xc0 | (c >> 6)); o += (char)(0x80 | (c & 0x3f)); }
      else { o += (char)(0xe0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3f)); o += (char)(0x80 | (c & 0x3f)); }
    }
  }
  Obj* b = newArray('B', (int)o.size());
  if (!b) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  memcpy(adata<uint8_t>(b), o.data(), o.size());
  RET_OBJ(b);
}
NAT(s_intern) { RET_OBJ(internString(R(a[0]))); }

// ---------- Throwable ----------
namespace vm { void fillTraceExt(JThread* t, Obj* o); }
NAT(t_fill) { fillTraceExt(t, R(a[0])); return N_OK; }
NAT(t_print) { printStack(R(a[0])); return N_OK; }

// ---------- numbers ----------
NAT(f_toBits) { r[0] = (uint32_t)a[0]; return N_OK; }
NAT(f_fromBits) { r[0] = (uint32_t)a[0]; return N_OK; }
NAT(d_toBits) { r[0] = a[0]; r[1] = a[1]; return N_OK; }
NAT(d_fromBits) { r[0] = a[0]; r[1] = a[1]; return N_OK; }
NAT(d_toString) {
  double d = getD(a); char b[40];
  if (d != d) strcpy(b, "NaN");
  else if (isinf(d)) strcpy(b, d > 0 ? "Infinity" : "-Infinity");
  else if (d == floor(d) && fabs(d) < 1e7) snprintf(b, sizeof b, "%.1f", d);
  else {
    for (int p = 1; p <= 17; p++) { snprintf(b, sizeof b, (fabs(d) >= 1e-3 && fabs(d) < 1e7) ? "%.*f" : "%.*E", p, d); if (strtod(b, nullptr) == d) break; }
    // trim trailing zeros of the fraction
    char* e = strchr(b, 'E'); std::string mant(b, e ? e - b : strlen(b)), ex = e ? e : "";
    if (mant.find('.') != std::string::npos) { while (mant.size() > 1 && mant.back() == '0') mant.pop_back(); if (mant.back() == '.') mant += '0'; }
    if (!ex.empty()) { int v = atoi(ex.c_str() + 1); ex = "E" + std::to_string(v); }
    snprintf(b, sizeof b, "%s%s", mant.c_str(), ex.c_str());
  }
  RET_OBJ(newString(b));
}
NAT(d_parse) {
  if (!a[0]) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  std::string s = toUtf8(R(a[0])); char* end;
  while (!s.empty() && s.back() <= ' ') s.pop_back();
  size_t st = 0; while (st < s.size() && s[st] <= ' ') st++;
  s = s.substr(st);
  if (!s.empty() && (s.back() == 'd' || s.back() == 'D' || s.back() == 'f' || s.back() == 'F')) s.pop_back();
  double d = strtod(s.c_str(), &end);
  if (s.empty() || *end) { throwNew(t, "java/lang/NumberFormatException", s.c_str()); return N_EXC; }
  putD(r, d); return N_OK;
}
#define M1(n, fn) NAT(n) { putD(r, fn(getD(a))); return N_OK; }
M1(m_sin, sin) M1(m_cos, cos) M1(m_tan, tan) M1(m_sqrt, sqrt) M1(m_ceil, ceil) M1(m_floor, floor)
M1(m_atan, atan) M1(m_asin, asin) M1(m_acos, acos) M1(m_exp, exp) M1(m_log, log)
NAT(m_atan2) { putD(r, atan2(getD(a), getD(a + 2))); return N_OK; }
NAT(m_pow) { putD(r, pow(getD(a), getD(a + 2))); return N_OK; }

// ---------- System / Runtime ----------
NAT(sys_time) { putL(r, host_millis()); return N_OK; }
NAT(sys_arraycopy) {
  Obj* s = R(a[0]); int sp = I(a[1]); Obj* d = R(a[2]); int dp = I(a[3]); int n = I(a[4]);
  if (!s || !d) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  if (!s->cls->isArray || !d->cls->isArray) { throwNew(t, "java/lang/ArrayStoreException"); return N_EXC; }
  bool sref = s->cls->comp != nullptr, dref = d->cls->comp != nullptr;
  if (sref != dref || (!sref && s->cls->elem != d->cls->elem)) { throwNew(t, "java/lang/ArrayStoreException"); return N_EXC; }
  if (n < 0 || sp < 0 || dp < 0 || sp + n > alen(s) || dp + n > alen(d)) { throwNew(t, "java/lang/ArrayIndexOutOfBoundsException"); return N_EXC; }
  int es = s->cls->elemSize;
  if (sref && !isSubclass(s->cls->comp, d->cls->comp)) {
    Obj** sa = adata<Obj*>(s); Obj** da = adata<Obj*>(d);
    for (int i = 0; i < n; i++) {
      Obj* v = sa[sp + i];
      if (v && !isSubclass(v->cls, d->cls->comp)) { throwNew(t, "java/lang/ArrayStoreException"); return N_EXC; }
      da[dp + i] = v;
    }
    return N_OK;
  }
  memmove(adata<uint8_t>(d) + (size_t)dp * es, adata<uint8_t>(s) + (size_t)sp * es, (size_t)n * es);
  return N_OK;
}
NAT(sys_ihash) { r[0] = (uint32_t)((uintptr_t)a[0] >> 3); return N_OK; }
NAT(sys_prop) {
  std::string k = a[0] ? toUtf8(R(a[0])) : "";
  const char* v = nullptr;
  if (k == "microedition.platform") v = "BomzhConsole";
  else if (k == "microedition.configuration") v = "CLDC-1.1";
  else if (k == "microedition.profiles") v = "MIDP-2.0";
  else if (k == "microedition.encoding") v = "UTF-8";
  else if (k == "microedition.locale") v = "ru-RU";
  RET_OBJ(v ? newString(v) : nullptr);
}
NAT(rt_free) { putL(r, (int64_t)heapFree()); return N_OK; }
NAT(rt_total) { putL(r, (int64_t)heapTotal()); return N_OK; }
NAT(rt_gc) { gc(); return N_OK; }
NAT(rt_exit) { exiting = true; host_exit(); t->state = T_DEAD; return N_RETRY; }

// ---------- Thread ----------
static int thVmSlot() { static int s = -1; if (s < 0) s = instFieldSlot(cThread, "vmThread"); return s; }
NAT(th_start0) {
  Obj* jt = R(a[0]);
  JThread* nt = newThread(jt);
  Method* entry = findMethod(cThread, "entry", "()V");
  slot_t arg = (slot_t)jt;
  pushCall(nt, entry, &arg);
  return N_OK;
}
NAT(th_current) { RET_OBJ(t->jthread); }
NAT(th_sleep) {
  if (t->retryPhase == 1) { t->retryPhase = 0; return N_OK; }
  int64_t ms = getL(a); if (ms < 0) { throwNew(t, "java/lang/IllegalArgumentException"); return N_EXC; }
  t->state = T_SLEEP; t->wakeAt = host_millis() + (ms ? ms : 1); t->retryPhase = 1;
  return N_RETRY;
}
NAT(th_yield) { t->yieldNow = true; return N_OK; }

// ---------- io ----------
NAT(ps_print) { std::string s = toUtf8(R(a[0])); host_log(s.c_str()); return N_OK; }

void registerLangNatives() {
  struct { const char* k; NativeFn f; } T[] = {
    {"java/lang/Object.getClass()Ljava/lang/Class;", o_getClass},
    {"java/lang/Object.hashCode()I", o_hashCode},
    {"java/lang/Object.notify()V", o_notify},
    {"java/lang/Object.notifyAll()V", o_notifyAll},
    {"java/lang/Object.wait(J)V", o_wait},
    {"java/lang/Class.getName()Ljava/lang/String;", c_getName},
    {"java/lang/Class.forName(Ljava/lang/String;)Ljava/lang/Class;", c_forName},
    {"java/lang/Class.newInstance()Ljava/lang/Object;", c_newInstance},
    {"java/lang/Class.isInstance(Ljava/lang/Object;)Z", c_isInstance},
    {"java/lang/Class.isInterface()Z", c_isInterface},
    {"java/lang/Class.isArray()Z", c_isArray},
    {"java/lang/Class.isAssignableFrom(Ljava/lang/Class;)Z", c_isAssignableFrom},
    {"java/lang/Class.readResource(Ljava/lang/String;)[B", c_readResource},
    {"java/lang/String.decode([BIILjava/lang/String;)[C", s_decode},
    {"java/lang/String.encode([CIILjava/lang/String;)[B", s_encode},
    {"java/lang/String.intern()Ljava/lang/String;", s_intern},
    {"java/lang/Throwable.fillInStackTrace()V", t_fill},
    {"java/lang/Throwable.printStackTrace()V", t_print},
    {"java/lang/Float.floatToIntBits(F)I", f_toBits},
    {"java/lang/Float.intBitsToFloat(I)F", f_fromBits},
    {"java/lang/Double.doubleToLongBits(D)J", d_toBits},
    {"java/lang/Double.longBitsToDouble(J)D", d_fromBits},
    {"java/lang/Double.toString(D)Ljava/lang/String;", d_toString},
    {"java/lang/Double.parseDouble(Ljava/lang/String;)D", d_parse},
    {"java/lang/Math.sin(D)D", m_sin}, {"java/lang/Math.cos(D)D", m_cos}, {"java/lang/Math.tan(D)D", m_tan},
    {"java/lang/Math.sqrt(D)D", m_sqrt}, {"java/lang/Math.ceil(D)D", m_ceil}, {"java/lang/Math.floor(D)D", m_floor},
    {"java/lang/Math.atan(D)D", m_atan}, {"java/lang/Math.atan2(DD)D", m_atan2}, {"java/lang/Math.asin(D)D", m_asin},
    {"java/lang/Math.acos(D)D", m_acos}, {"java/lang/Math.exp(D)D", m_exp}, {"java/lang/Math.log(D)D", m_log},
    {"java/lang/Math.pow(DD)D", m_pow},
    {"java/lang/System.currentTimeMillis()J", sys_time},
    {"java/lang/System.arraycopy(Ljava/lang/Object;ILjava/lang/Object;II)V", sys_arraycopy},
    {"java/lang/System.identityHashCode(Ljava/lang/Object;)I", sys_ihash},
    {"java/lang/System.getProperty(Ljava/lang/String;)Ljava/lang/String;", sys_prop},
    {"java/lang/Runtime.freeMemory()J", rt_free},
    {"java/lang/Runtime.totalMemory()J", rt_total},
    {"java/lang/Runtime.gc()V", rt_gc},
    {"java/lang/Runtime.exit(I)V", rt_exit},
    {"java/lang/Thread.start0()V", th_start0},
    {"java/lang/Thread.currentThread()Ljava/lang/Thread;", th_current},
    {"java/lang/Thread.sleep(J)V", th_sleep},
    {"java/lang/Thread.yield()V", th_yield},
    {"java/io/PrintStream.print0(Ljava/lang/String;)V", ps_print},
  };
  for (auto& e : T) registerNative(e.k, e.f);
}

// ---------- start-up ----------
namespace vm {
bool boot(const char* rtPath, const char* jarPath, size_t heapBytes, const char* mainClass, const char* bootMethod) {
  heapInit(heapBytes);
  registerLangNatives();
  registerMidpNatives();
  if (!strncmp(rtPath, "mem:", 4)) { addClassPathMem(rtJarData, rtJarSize); }
  else addClassPath(rtPath);
  if (jarPath) addClassPath(jarPath);
  cObject = findClass("java/lang/Object");
  cClass = findClass("java/lang/Class");
  cString = findClass("java/lang/String");
  cThrowable = findClass("java/lang/Throwable");
  cThread = findClass("java/lang/Thread");
  if (!cObject || !cClass || !cString || !cThrowable || !cThread) { host_log("runtime classes missing\n"); return false; }
  interpInit();
  heapSetOom(makeThrowable("java/lang/OutOfMemoryError", nullptr));
  // main thread
  Obj* jt = newObject(cThread);
  fields(jt)[instFieldSlot(cThread, "name")] = (slot_t)newString("main");
  fields(jt)[instFieldSlot(cThread, "priority")] = 5;
  fields(jt)[instFieldSlot(cThread, "alive")] = 1;
  JThread* t = newThread(jt);
  // bootMethod: "javax/microedition/midlet/MIDlet.boot(Ljava/lang/String;)V" or a static main(String[])
  Class* bc; Method* bm;
  std::string bmS = bootMethod;
  size_t dot = bmS.find('.'), par = bmS.find('(');
  bc = findClass(bmS.substr(0, dot).c_str());
  if (!bc) { host_log("boot class missing\n"); return false; }
  bm = findMethod(bc, bmS.substr(dot + 1, par - dot - 1).c_str(), bmS.substr(par).c_str());
  if (!bm) { host_log("boot method missing\n"); return false; }
  std::string mc = mainClass ? mainClass : "";
  if (mc.empty()) {   // MIDlet-1: name, icon, class
    std::vector<uint8_t> d;
    if (readResource("META-INF/MANIFEST.MF", d)) {
      std::string s(d.begin(), d.end());
      size_t p = s.find("MIDlet-1:");
      if (p != std::string::npos) {
        size_t e = s.find('\n', p); std::string l = s.substr(p + 9, e - p - 9);
        size_t c = l.rfind(','); if (c != std::string::npos) l = l.substr(c + 1);
        while (!l.empty() && (l[0] == ' ')) l.erase(0, 1);
        while (!l.empty() && (l.back() == ' ' || l.back() == '\r')) l.pop_back();
        mc = l;
      }
    }
  }
  slot_t arg = (slot_t)newString(mc.c_str());
  pushCall(t, bm, &arg);
  return true;
}
}
