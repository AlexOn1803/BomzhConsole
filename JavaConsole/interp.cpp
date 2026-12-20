#pragma GCC optimize("O2")
// Bytecode interpreter, green threads, monitors, exceptions, class initialisation.
#include "vm.h"
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <unordered_map>

namespace vm {
std::vector<JThread*> threads;
JThread* cur;
bool exiting;
std::unordered_map<std::u16string, Obj*> internTab;
static int sValue = -1, sOffset, sCount, tMessage, tTrace, thVm;
enum { FK_NORMAL = 0, FK_CLINIT = 1, FK_DEFERRED = 2, FK_ENTRY = 3 };
// frame kind lives in the low bits of Frame::clinit when it is not a class pointer
#define FKIND(f) ((uintptr_t)(f).clinit < 8 ? (int)(uintptr_t)(f).clinit : FK_CLINIT)

int64_t now() { return host_millis(); }

// ---------- strings ----------
static void strSlots() {
  if (sValue >= 0) return;
  sValue = instFieldSlot(cString, "value"); sOffset = instFieldSlot(cString, "offset"); sCount = instFieldSlot(cString, "count");
}
Obj* newString(const uint16_t* s, int n) {
  strSlots();
  Obj* a = newArray('C', n);
  if (!a) return nullptr;
  memcpy(adata<uint16_t>(a), s, n * 2);
  Obj* o = newObject(cString);           // 'a' is on the C stack: safe from GC
  if (!o) return nullptr;
  fields(o)[sValue] = (slot_t)a; fields(o)[sOffset] = 0; fields(o)[sCount] = n;
  return o;
}
static std::u16string fromUtf8(const char* s, size_t n) {   // modified UTF-8 / UTF-8
  std::u16string r; r.reserve(n);
  for (size_t i = 0; i < n;) {
    uint8_t c = s[i];
    if (c < 0x80) { r += (char16_t)c; i++; }
    else if ((c & 0xe0) == 0xc0 && i + 1 < n) { r += (char16_t)(((c & 0x1f) << 6) | (s[i + 1] & 0x3f)); i += 2; }
    else if ((c & 0xf0) == 0xe0 && i + 2 < n) { r += (char16_t)(((c & 0x0f) << 12) | ((s[i + 1] & 0x3f) << 6) | (s[i + 2] & 0x3f)); i += 3; }
    else if ((c & 0xf8) == 0xf0 && i + 3 < n) {
      uint32_t cp = ((c & 7) << 18) | ((s[i + 1] & 0x3f) << 12) | ((s[i + 2] & 0x3f) << 6) | (s[i + 3] & 0x3f); cp -= 0x10000;
      r += (char16_t)(0xd800 + (cp >> 10)); r += (char16_t)(0xdc00 + (cp & 0x3ff)); i += 4;
    } else { r += (char16_t)'?'; i++; }
  }
  return r;
}
Obj* newString(const char* utf8) { std::u16string u = fromUtf8(utf8, strlen(utf8)); return newString((const uint16_t*)u.data(), (int)u.size()); }
static std::u16string u16(Obj* s) {
  strSlots();
  Obj* a = R(fields(s)[sValue]);
  return std::u16string((char16_t*)adata<uint16_t>(a) + I(fields(s)[sOffset]), I(fields(s)[sCount]));
}
std::string toUtf8(Obj* s) {
  if (!s) return "null";
  std::u16string u = u16(s); std::string r;
  for (size_t i = 0; i < u.size(); i++) {
    uint32_t c = u[i];
    if (c >= 0xd800 && c < 0xdc00 && i + 1 < u.size()) { c = 0x10000 + ((c - 0xd800) << 10) + (u[i + 1] - 0xdc00); i++; }
    if (c < 0x80) r += (char)c;
    else if (c < 0x800) { r += (char)(0xc0 | (c >> 6)); r += (char)(0x80 | (c & 0x3f)); }
    else if (c < 0x10000) { r += (char)(0xe0 | (c >> 12)); r += (char)(0x80 | ((c >> 6) & 0x3f)); r += (char)(0x80 | (c & 0x3f)); }
    else { r += (char)(0xf0 | (c >> 18)); r += (char)(0x80 | ((c >> 12) & 0x3f)); r += (char)(0x80 | ((c >> 6) & 0x3f)); r += (char)(0x80 | (c & 0x3f)); }
  }
  return r;
}
Obj* internString(Obj* s) {
  std::u16string k = u16(s);
  auto it = internTab.find(k);
  if (it != internTab.end()) return it->second;
  internTab[k] = s; return s;
}
static Obj* constString(const char* utf8) {
  std::u16string k = fromUtf8(utf8, strlen(utf8));
  auto it = internTab.find(k);
  if (it != internTab.end()) return it->second;
  Obj* s = newString((const uint16_t*)k.data(), (int)k.size());
  if (s) internTab[k] = s;
  return s;
}

// ---------- objects ----------
Obj* newObject(Class* c) { return alloc(c, sizeof(Obj) + sizeof(slot_t) * c->instSlots); }
Obj* newArray(Class* ac, int32_t n) {
  Obj* a = alloc(ac, arrDataOff() + (size_t)ac->elemSize * n);
  if (a) ((Arr*)a)->length = n;
  return a;
}
Obj* newArray(char e, int32_t n) { char nm[3] = {'[', e, 0}; return newArray(findClass(nm), n); }

// ---------- exceptions ----------
Obj* makeThrowable(const char* cn, const char* msg) {
  Class* c = findClass(cn);
  if (!c) c = findClass("java/lang/Error");
  Obj* o = newObject(c);
  if (!o) return nullptr;
  if (msg) { Obj* m = newString(msg); fields(o)[tMessage] = (slot_t)m; }
  return o;
}
static void fillTrace(JThread* t, Obj* thr);
void throwNew(JThread* t, const char* cn, const char* msg) {
  Obj* o = makeThrowable(cn, msg);
  if (o) fillTrace(t, o);
  t->exc = o;
}
static void fillTrace(JThread* t, Obj* thr) {
  int n = t->nframes, skip = 0;
  // skip frames that belong to building this throwable
  while (skip < n) {
    Method* m = t->frames[n - 1 - skip].m;
    if ((m->name[0] == '<' && m->name[1] == 'i' && isSubclass(m->cls, cThrowable)) || !strcmp(m->name, "fillInStackTrace")) skip++; else break;
  }
  int k = n - skip;
  Obj* a = newArray('J', k * 2);
  if (!a) return;
  int64_t* d = adata<int64_t>(a);
  for (int i = 0; i < k; i++) {
    Frame& f = t->frames[n - 1 - skip - i];
    d[i * 2] = (int64_t)(intptr_t)f.m;
    d[i * 2 + 1] = f.m->code ? (int64_t)(f.pc - f.m->code) : -1;
  }
  fields(thr)[tTrace] = (slot_t)a;
}
static int lineOf(Method* m, int pc) {
  int line = -1;
  for (int i = 0; i < m->nlines; i++) {
    const uint8_t* e = m->lineTab + i * 4;
    int st = (e[0] << 8) | e[1];
    if (st <= pc) line = (e[2] << 8) | e[3];
  }
  return line;
}
void printStack(Obj* thr) {
  std::string s = thr->cls->name;  // dotted below
  for (char& ch : s) if (ch == '/') ch = '.';
  Obj* msg = R(fields(thr)[tMessage]);
  if (msg) s += ": " + toUtf8(msg);
  host_log(s.c_str()); host_log("\n");
  Obj* a = R(fields(thr)[tTrace]);
  if (!a) return;
  int64_t* d = adata<int64_t>(a);
  for (int i = 0; i < alen(a) / 2 && i < 25; i++) {
    Method* m = (Method*)(intptr_t)d[i * 2];
    char b[300];
    std::string cn = m->cls->name; for (char& ch : cn) if (ch == '/') ch = '.';
    snprintf(b, sizeof b, "\tat %s.%s(%s:%d)\n", cn.c_str(), m->name, m->cls->srcFile ? m->cls->srcFile : "?", lineOf(m, (int)d[i * 2 + 1]));
    host_log(b);
  }
}

// ---------- monitors ----------
struct Mon { JThread* owner; int count; };
static std::unordered_map<Obj*, Mon> mons;
void sweepMonitors() {
  for (auto it = mons.begin(); it != mons.end();) { if (!(it->first->flags & OF_MARK)) it = mons.erase(it); else ++it; }
}
static bool tryEnter(JThread* t, Obj* o, int count = 1) {
  Mon& m = mons[o];
  if (!m.owner) { m.owner = t; m.count = count; return true; }
  if (m.owner == t) { m.count += count; return true; }
  return false;
}
bool monitorExit(JThread* t, Obj* o) {
  auto it = mons.find(o);
  if (it == mons.end() || it->second.owner != t) return false;
  if (--it->second.count == 0) mons.erase(it);
  return true;
}
void notify(Obj* o, bool all) {
  for (JThread* t : threads) if (t->state == T_WAIT && t->monObj == o && !t->notified) { t->notified = true; if (!all) return; }
}
NRes wait(JThread* t, Obj* o, int64_t ms) {
  if (t->retryPhase == 2) { t->retryPhase = 0; return N_OK; }
  auto it = mons.find(o);
  if (it == mons.end() || it->second.owner != t) { throwNew(t, "java/lang/IllegalMonitorStateException"); return N_EXC; }
  t->savedCount = it->second.count; mons.erase(it);
  t->state = T_WAIT; t->monObj = o; t->notified = false; t->wakeAt = ms > 0 ? now() + ms : 0; t->retryPhase = 1;
  return N_RETRY;
}

// ---------- threads ----------
static int nextTid = 1;
JThread* newThread(Obj* jt) {
  JThread* t = new JThread(); memset(t, 0, sizeof(*t));
  t->id = nextTid++; t->jthread = jt;
  size_t ss = 12 * 1024;                      // slots
  t->stack = (slot_t*)host_alloc_big(ss * sizeof(slot_t)); t->stackEnd = t->stack + ss;
  t->maxFrames = 400; t->frames = (Frame*)host_alloc_big(sizeof(Frame) * t->maxFrames);
  t->state = T_RUN;
  if (jt) fields(jt)[thVm] = t->id;
  threads.push_back(t);
  return t;
}
void pushCall(JThread* t, Method* m, const slot_t* args) {
  slot_t* base = t->nframes ? t->frames[t->nframes - 1].sp : t->stack;
  memcpy(base, args, sizeof(slot_t) * m->argSlots);
  Frame& f = t->frames[t->nframes++];
  f.m = m; f.pc = m->code; f.locals = base; f.sp = base + m->maxLocals; f.clinit = (Class*)(uintptr_t)FK_ENTRY; f.lockObj = nullptr;
}

// ---------- class init ----------
// true = class ready; false = a <clinit> frame was pushed (re-run the instruction afterwards)
static bool pushFrame(JThread* t, Method* m, slot_t* locals, int kind, Class* clinit);
static bool ensureInit(JThread* t, Class* c) {
  if (c->state == CS_INITED) return true;
  if (c->state == CS_INITING) return c->initThread == t;   // other thread: caller yields
  if (c->super && c->super->state != CS_INITED) return ensureInit(t, c->super);
  // string constants of static fields
  for (int i = 0; i < c->nfields; i++) {
    Field& f = c->fields[i];
    if ((f.access & ACC_STATIC) && f.isRef() && (c->statics[f.slot] & 0x80000000u) && !(c->statics[f.slot] & 0x7fff0000u)) {
      uint16_t idx = (uint16_t)c->statics[f.slot];
      c->statics[f.slot] = (slot_t)constString((const char*)c->cp[c->cp[idx].a].p);
    }
  }
  c->state = CS_INITING; c->initThread = t;
  Method* ci = nullptr;
  for (int i = 0; i < c->nmethods; i++) if (!strcmp(c->methods[i].name, "<clinit>")) ci = &c->methods[i];
  if (!ci) { c->state = CS_INITED; return true; }
  Frame& top = t->frames[t->nframes - 1];
  if (!pushFrame(t, ci, top.sp, FK_CLINIT, c)) return false;
  return false;
}

// ---------- resolution ----------
static Class* resClass(JThread* t, Class* c, uint16_t idx) {
  CpEntry& e = c->cp[idx];
  if (e.resolved) return (Class*)e.p;
  const char* n = (const char*)c->cp[e.a].p;
  Class* k = findClass(n);
  if (!k) { throwNew(t, "java/lang/NoClassDefFoundError", n); return nullptr; }
  e.p = k; e.resolved = 1;
  return k;
}
static Field* resField(JThread* t, Class* c, uint16_t idx) {
  CpEntry& e = c->cp[idx];
  if (e.resolved) return (Field*)e.p;
  Class* k = resClass(t, c, e.a); if (!k) return nullptr;
  CpEntry& nt = c->cp[e.b];
  Field* f = findField(k, (const char*)c->cp[nt.a].p, (const char*)c->cp[nt.b].p);
  if (!f) { std::string s = std::string(k->name) + "." + (const char*)c->cp[nt.a].p; throwNew(t, "java/lang/NoSuchFieldError", s.c_str()); return nullptr; }
  e.p = f; e.resolved = 1;
  return f;
}
static Method* resMethod(JThread* t, Class* c, uint16_t idx) {
  CpEntry& e = c->cp[idx];
  if (e.resolved) return (Method*)e.p;
  Class* k = resClass(t, c, e.a); if (!k) return nullptr;
  CpEntry& nt = c->cp[e.b];
  const char* name = (const char*)c->cp[nt.a].p; const char* desc = (const char*)c->cp[nt.b].p;
  Method* m = findMethod(k->isArray ? cObject : k, name, desc);
  if (!m) { std::string s = std::string(k->name) + "." + name + desc; throwNew(t, "java/lang/NoSuchMethodError", s.c_str()); return nullptr; }
  e.p = m; e.resolved = 1;
  return m;
}

static bool pushFrame(JThread* t, Method* m, slot_t* locals, int kind, Class* clinit) {
  if (t->nframes >= t->maxFrames || locals + m->maxLocals + m->maxStack + 4 > t->stackEnd) {
    throwNew(t, "java/lang/StackOverflowError"); return false;
  }
  Frame& f = t->frames[t->nframes++];
  f.m = m; f.pc = m->code; f.locals = locals;
  for (int i = m->argSlots; i < m->maxLocals; i++) locals[i] = 0;
  f.sp = locals + m->maxLocals;
  f.clinit = kind == FK_CLINIT ? clinit : (Class*)(uintptr_t)kind;
  f.lockObj = nullptr;
  return true;
}

// Unwinds to a handler. Returns false if the thread has no frames left.
static bool handleException(JThread* t) {
  Obj* ex = t->exc;
  while (t->nframes > 0) {
    Frame& f = t->frames[t->nframes - 1];
    Method* m = f.m;
    if (m->code) {
      int pc = (int)(f.pc - m->code);
      for (int i = 0; i < m->nex; i++) {
        ExEntry& e = m->ex[i];
        if (pc < e.start || pc >= e.end) continue;
        if (e.type) {
          Class* ct = resClass(t, m->cls, e.type);
          if (!ct) { t->exc = ex; continue; }
          if (!isSubclass(ex->cls, ct)) continue;
        }
        f.pc = m->code + e.handler;
        f.sp = f.locals + m->maxLocals;
        *f.sp++ = (slot_t)ex;
        t->exc = nullptr;
        return true;
      }
    }
    if (f.lockObj) monitorExit(t, f.lockObj);
    int kind = FKIND(f);
    if (kind == FK_CLINIT) { f.clinit->state = CS_INITED; }   // erroneous init: keep going
    t->nframes--;
    if (kind == FK_ENTRY && t->nframes == 0) break;
  }
  // uncaught
  host_log("Uncaught exception in thread "); char b[16]; snprintf(b, sizeof b, "%d: ", t->id); host_log(b);
  printStack(ex);
  t->exc = nullptr; t->nframes = 0; t->state = T_DEAD;
  return false;
}

static inline int invLen(const uint8_t* pc) { return *pc == 0xb9 ? 5 : 3; }

// ---------- interpreter ----------
uint64_t ops;
static void run(JThread* t, int budget) {
  int budget0 = budget; struct Cnt { int& b; int b0; ~Cnt() { ops += b0 - b; } } cnt_{budget, budget0};
  Frame* f; Method* m; const uint8_t* pc; slot_t* sp; slot_t* lv; Class* cls; CpEntry* cp;
#define LOAD() do { f = &t->frames[t->nframes - 1]; m = f->m; pc = f->pc; sp = f->sp; lv = f->locals; cls = m->cls; cp = cls->cp; } while (0)
#define SAVE() (f->pc = pc, f->sp = sp)
#define THROW(cn, msg) do { SAVE(); throwNew(t, cn, msg); goto exc; } while (0)
#define NPE() THROW("java/lang/NullPointerException", nullptr)
#define CHECKEXC() do { if (t->exc) goto exc; } while (0)
#define INIT(k) do { int nf_ = t->nframes; if (!ensureInit(t, (k))) { CHECKEXC(); if (t->nframes != nf_) { LOAD(); goto nextop; } SAVE(); return; } } while (0)
#define U2(p) ((uint16_t)(((p)[0] << 8) | (p)[1]))
#define S2(p) ((int16_t)(((p)[0] << 8) | (p)[1]))
#define S4(p) ((int32_t)(((uint32_t)(p)[0] << 24) | ((p)[1] << 16) | ((p)[2] << 8) | (p)[3]))
#define PUSHI(v) (*sp++ = (slot_t)(uint32_t)(int32_t)(v))
#define POPI() I(*--sp)
#define PUSHL(v) do { putL(sp, (v)); sp += 2; } while (0)
#define POPL() (sp -= 2, getL(sp))
#define PUSHF(v) do { putF(sp, (v)); sp++; } while (0)
#define POPF() (--sp, getF(sp))
#define PUSHD(v) do { putD(sp, (v)); sp += 2; } while (0)
#define POPD() (sp -= 2, getD(sp))
#define ARRCHK(a, i) do { if (!(a)) NPE(); if ((uint32_t)(i) >= (uint32_t)alen(a)) { char _b[24]; snprintf(_b, sizeof _b, "%d", (int)(i)); THROW("java/lang/ArrayIndexOutOfBoundsException", _b); } } while (0)

  if (t->nframes == 0) return;
  LOAD();
  while (budget-- > 0) {
    uint8_t op = *pc;
    switch (op) {
      case 0x00: pc++; break;
      case 0x01: *sp++ = 0; pc++; break;
      case 0x02: case 0x03: case 0x04: case 0x05: case 0x06: case 0x07: case 0x08: PUSHI(op - 3); pc++; break;
      case 0x09: case 0x0a: PUSHL(op - 9); pc++; break;
      case 0x0b: case 0x0c: case 0x0d: PUSHF((float)(op - 0x0b)); pc++; break;
      case 0x0e: case 0x0f: PUSHD((double)(op - 0x0e)); pc++; break;
      case 0x10: PUSHI((int8_t)pc[1]); pc += 2; break;
      case 0x11: PUSHI(S2(pc + 1)); pc += 3; break;
      case 0x12: case 0x13: case 0x14: {   // ldc, ldc_w, ldc2_w
        uint16_t idx = op == 0x12 ? pc[1] : U2(pc + 1);
        CpEntry& e = cp[idx];
        if (e.tag == 3 || e.tag == 4) *sp++ = e.v;
        else if (e.tag == 5 || e.tag == 6) { putL(sp, (int64_t)(((uint64_t)e.v2 << 32) | e.v)); sp += 2; }
        else if (e.tag == 8) {
          if (!e.resolved) { SAVE(); Obj* s = constString((const char*)cp[e.a].p); if (!s) THROW("java/lang/OutOfMemoryError", nullptr); e.p = s; e.resolved = 1; }
          *sp++ = (slot_t)e.p;
        } else if (e.tag == 7) {
          SAVE(); Class* k = resClass(t, cls, idx); CHECKEXC();
          Obj* mo = mirrorOf(k); *sp++ = (slot_t)mo;
        } else THROW("java/lang/InternalError", "ldc");
        pc += op == 0x12 ? 2 : 3; break;
      }
      case 0x15: case 0x17: case 0x19: *sp++ = lv[pc[1]]; pc += 2; break;          // iload fload aload
      case 0x16: case 0x18: sp[0] = lv[pc[1]]; sp[1] = lv[pc[1] + 1]; sp += 2; pc += 2; break;
      case 0x1a: case 0x1b: case 0x1c: case 0x1d: *sp++ = lv[op - 0x1a]; pc++; break;
      case 0x1e: case 0x1f: case 0x20: case 0x21: sp[0] = lv[op - 0x1e]; sp[1] = lv[op - 0x1e + 1]; sp += 2; pc++; break;
      case 0x22: case 0x23: case 0x24: case 0x25: *sp++ = lv[op - 0x22]; pc++; break;
      case 0x26: case 0x27: case 0x28: case 0x29: sp[0] = lv[op - 0x26]; sp[1] = lv[op - 0x26 + 1]; sp += 2; pc++; break;
      case 0x2a: case 0x2b: case 0x2c: case 0x2d: *sp++ = lv[op - 0x2a]; pc++; break;
      case 0x2e: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHI(adata<int32_t>(a)[i]); pc++; break; }
      case 0x2f: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHL(adata<int64_t>(a)[i]); pc++; break; }
      case 0x30: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); *sp++ = (uint32_t)adata<uint32_t>(a)[i]; pc++; break; }
      case 0x31: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHL(adata<int64_t>(a)[i]); pc++; break; }
      case 0x32: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); *sp++ = (slot_t)adata<Obj*>(a)[i]; pc++; break; }
      case 0x33: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHI(adata<int8_t>(a)[i]); pc++; break; }
      case 0x34: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHI(adata<uint16_t>(a)[i]); pc++; break; }
      case 0x35: { int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); PUSHI(adata<int16_t>(a)[i]); pc++; break; }
      case 0x36: case 0x38: case 0x3a: lv[pc[1]] = *--sp; pc += 2; break;
      case 0x37: case 0x39: sp -= 2; lv[pc[1]] = sp[0]; lv[pc[1] + 1] = sp[1]; pc += 2; break;
      case 0x3b: case 0x3c: case 0x3d: case 0x3e: lv[op - 0x3b] = *--sp; pc++; break;
      case 0x3f: case 0x40: case 0x41: case 0x42: sp -= 2; lv[op - 0x3f] = sp[0]; lv[op - 0x3f + 1] = sp[1]; pc++; break;
      case 0x43: case 0x44: case 0x45: case 0x46: lv[op - 0x43] = *--sp; pc++; break;
      case 0x47: case 0x48: case 0x49: case 0x4a: sp -= 2; lv[op - 0x47] = sp[0]; lv[op - 0x47 + 1] = sp[1]; pc++; break;
      case 0x4b: case 0x4c: case 0x4d: case 0x4e: lv[op - 0x4b] = *--sp; pc++; break;
      case 0x4f: { int v = POPI(); int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); adata<int32_t>(a)[i] = v; pc++; break; }
      case 0x50: case 0x52: { int64_t v = POPL(); int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); adata<int64_t>(a)[i] = v; pc++; break; }
      case 0x51: { uint32_t v = (uint32_t)*--sp; int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); adata<uint32_t>(a)[i] = v; pc++; break; }
      case 0x53: {
        Obj* v = R(*--sp); int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i);
        if (v && a->cls->comp && !isSubclass(v->cls, a->cls->comp)) { sp += 3; THROW("java/lang/ArrayStoreException", v->cls->name); }
        adata<Obj*>(a)[i] = v; pc++; break;
      }
      case 0x54: { int v = POPI(); int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); adata<int8_t>(a)[i] = (int8_t)v; pc++; break; }
      case 0x55: case 0x56: { int v = POPI(); int i = POPI(); Obj* a = R(*--sp); ARRCHK(a, i); adata<uint16_t>(a)[i] = (uint16_t)v; pc++; break; }
      case 0x57: sp--; pc++; break;
      case 0x58: sp -= 2; pc++; break;
      case 0x59: sp[0] = sp[-1]; sp++; pc++; break;
      case 0x5a: { slot_t a = sp[-1], b = sp[-2]; sp[-2] = a; sp[-1] = b; sp[0] = a; sp++; pc++; break; }
      case 0x5b: { slot_t a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = a; sp[-2] = c; sp[-1] = b; sp[0] = a; sp++; pc++; break; }
      case 0x5c: sp[0] = sp[-2]; sp[1] = sp[-1]; sp += 2; pc++; break;
      case 0x5d: { slot_t a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = b; sp[-2] = a; sp[-1] = c; sp[0] = b; sp[1] = a; sp += 2; pc++; break; }
      case 0x5e: { slot_t a = sp[-1], b = sp[-2], c = sp[-3], d = sp[-4]; sp[-4] = b; sp[-3] = a; sp[-2] = d; sp[-1] = c; sp[0] = b; sp[1] = a; sp += 2; pc++; break; }
      case 0x5f: { slot_t a = sp[-1]; sp[-1] = sp[-2]; sp[-2] = a; pc++; break; }
      case 0x60: { int b = POPI(); int a = POPI(); PUSHI((int32_t)((uint32_t)a + (uint32_t)b)); pc++; break; }
      case 0x61: { int64_t b = POPL(); int64_t a = POPL(); PUSHL((int64_t)((uint64_t)a + (uint64_t)b)); pc++; break; }
      case 0x62: { float b = POPF(); float a = POPF(); PUSHF(a + b); pc++; break; }
      case 0x63: { double b = POPD(); double a = POPD(); PUSHD(a + b); pc++; break; }
      case 0x64: { int b = POPI(); int a = POPI(); PUSHI((int32_t)((uint32_t)a - (uint32_t)b)); pc++; break; }
      case 0x65: { int64_t b = POPL(); int64_t a = POPL(); PUSHL((int64_t)((uint64_t)a - (uint64_t)b)); pc++; break; }
      case 0x66: { float b = POPF(); float a = POPF(); PUSHF(a - b); pc++; break; }
      case 0x67: { double b = POPD(); double a = POPD(); PUSHD(a - b); pc++; break; }
      case 0x68: { int b = POPI(); int a = POPI(); PUSHI((int32_t)((uint32_t)a * (uint32_t)b)); pc++; break; }
      case 0x69: { int64_t b = POPL(); int64_t a = POPL(); PUSHL((int64_t)((uint64_t)a * (uint64_t)b)); pc++; break; }
      case 0x6a: { float b = POPF(); float a = POPF(); PUSHF(a * b); pc++; break; }
      case 0x6b: { double b = POPD(); double a = POPD(); PUSHD(a * b); pc++; break; }
      case 0x6c: case 0x70: {
        int b = POPI(); int a = POPI();
        if (!b) { sp += 2; THROW("java/lang/ArithmeticException", "/ by zero"); }
        if (b == -1) PUSHI(op == 0x6c ? (int32_t)(0u - (uint32_t)a) : 0);
        else PUSHI(op == 0x6c ? a / b : a % b);
        pc++; break;
      }
      case 0x6d: case 0x71: {
        int64_t b = POPL(); int64_t a = POPL();
        if (!b) { sp += 4; THROW("java/lang/ArithmeticException", "/ by zero"); }
        if (b == -1) PUSHL(op == 0x6d ? (int64_t)(0ull - (uint64_t)a) : 0);
        else PUSHL(op == 0x6d ? a / b : a % b);
        pc++; break;
      }
      case 0x6e: { float b = POPF(); float a = POPF(); PUSHF(a / b); pc++; break; }
      case 0x6f: { double b = POPD(); double a = POPD(); PUSHD(a / b); pc++; break; }
      case 0x72: { float b = POPF(); float a = POPF(); PUSHF(fmodf(a, b)); pc++; break; }
      case 0x73: { double b = POPD(); double a = POPD(); PUSHD(fmod(a, b)); pc++; break; }
      case 0x74: { int a = POPI(); PUSHI((int32_t)(0u - (uint32_t)a)); pc++; break; }
      case 0x75: { int64_t a = POPL(); PUSHL((int64_t)(0ull - (uint64_t)a)); pc++; break; }
      case 0x76: { float a = POPF(); PUSHF(-a); pc++; break; }
      case 0x77: { double a = POPD(); PUSHD(-a); pc++; break; }
      case 0x78: { int b = POPI(); int a = POPI(); PUSHI((int32_t)((uint32_t)a << (b & 31))); pc++; break; }
      case 0x79: { int b = POPI(); int64_t a = POPL(); PUSHL((int64_t)((uint64_t)a << (b & 63))); pc++; break; }
      case 0x7a: { int b = POPI(); int a = POPI(); PUSHI(a >> (b & 31)); pc++; break; }
      case 0x7b: { int b = POPI(); int64_t a = POPL(); PUSHL(a >> (b & 63)); pc++; break; }
      case 0x7c: { int b = POPI(); int a = POPI(); PUSHI((int32_t)((uint32_t)a >> (b & 31))); pc++; break; }
      case 0x7d: { int b = POPI(); int64_t a = POPL(); PUSHL((int64_t)((uint64_t)a >> (b & 63))); pc++; break; }
      case 0x7e: { int b = POPI(); int a = POPI(); PUSHI(a & b); pc++; break; }
      case 0x7f: { int64_t b = POPL(); int64_t a = POPL(); PUSHL(a & b); pc++; break; }
      case 0x80: { int b = POPI(); int a = POPI(); PUSHI(a | b); pc++; break; }
      case 0x81: { int64_t b = POPL(); int64_t a = POPL(); PUSHL(a | b); pc++; break; }
      case 0x82: { int b = POPI(); int a = POPI(); PUSHI(a ^ b); pc++; break; }
      case 0x83: { int64_t b = POPL(); int64_t a = POPL(); PUSHL(a ^ b); pc++; break; }
      case 0x84: lv[pc[1]] = (slot_t)(uint32_t)(I(lv[pc[1]]) + (int8_t)pc[2]); pc += 3; break;
      case 0x85: { int a = POPI(); PUSHL((int64_t)a); pc++; break; }
      case 0x86: { int a = POPI(); PUSHF((float)a); pc++; break; }
      case 0x87: { int a = POPI(); PUSHD((double)a); pc++; break; }
      case 0x88: { int64_t a = POPL(); PUSHI((int32_t)a); pc++; break; }
      case 0x89: { int64_t a = POPL(); PUSHF((float)a); pc++; break; }
      case 0x8a: { int64_t a = POPL(); PUSHD((double)a); pc++; break; }
#define F2I(x, T, MIN, MAX) ((x) != (x) ? (T)0 : (x) >= (double)MAX ? MAX : (x) <= (double)MIN ? MIN : (T)(x))
      case 0x8b: { float a = POPF(); PUSHI(F2I(a, int32_t, INT32_MIN, INT32_MAX)); pc++; break; }
      case 0x8c: { float a = POPF(); PUSHL(F2I(a, int64_t, INT64_MIN, INT64_MAX)); pc++; break; }
      case 0x8d: { float a = POPF(); PUSHD((double)a); pc++; break; }
      case 0x8e: { double a = POPD(); PUSHI(F2I(a, int32_t, INT32_MIN, INT32_MAX)); pc++; break; }
      case 0x8f: { double a = POPD(); PUSHL(F2I(a, int64_t, INT64_MIN, INT64_MAX)); pc++; break; }
      case 0x90: { double a = POPD(); PUSHF((float)a); pc++; break; }
      case 0x91: { int a = POPI(); PUSHI((int8_t)a); pc++; break; }
      case 0x92: { int a = POPI(); PUSHI((uint16_t)a); pc++; break; }
      case 0x93: { int a = POPI(); PUSHI((int16_t)a); pc++; break; }
      case 0x94: { int64_t b = POPL(); int64_t a = POPL(); PUSHI(a < b ? -1 : a > b ? 1 : 0); pc++; break; }
      case 0x95: case 0x96: { float b = POPF(); float a = POPF(); PUSHI(a < b ? -1 : a > b ? 1 : a == b ? 0 : (op == 0x95 ? -1 : 1)); pc++; break; }
      case 0x97: case 0x98: { double b = POPD(); double a = POPD(); PUSHI(a < b ? -1 : a > b ? 1 : a == b ? 0 : (op == 0x97 ? -1 : 1)); pc++; break; }
      case 0x99: { int a = POPI(); pc += a == 0 ? S2(pc + 1) : 3; break; }
      case 0x9a: { int a = POPI(); pc += a != 0 ? S2(pc + 1) : 3; break; }
      case 0x9b: { int a = POPI(); pc += a < 0 ? S2(pc + 1) : 3; break; }
      case 0x9c: { int a = POPI(); pc += a >= 0 ? S2(pc + 1) : 3; break; }
      case 0x9d: { int a = POPI(); pc += a > 0 ? S2(pc + 1) : 3; break; }
      case 0x9e: { int a = POPI(); pc += a <= 0 ? S2(pc + 1) : 3; break; }
      case 0x9f: { int b = POPI(); int a = POPI(); pc += a == b ? S2(pc + 1) : 3; break; }
      case 0xa0: { int b = POPI(); int a = POPI(); pc += a != b ? S2(pc + 1) : 3; break; }
      case 0xa1: { int b = POPI(); int a = POPI(); pc += a < b ? S2(pc + 1) : 3; break; }
      case 0xa2: { int b = POPI(); int a = POPI(); pc += a >= b ? S2(pc + 1) : 3; break; }
      case 0xa3: { int b = POPI(); int a = POPI(); pc += a > b ? S2(pc + 1) : 3; break; }
      case 0xa4: { int b = POPI(); int a = POPI(); pc += a <= b ? S2(pc + 1) : 3; break; }
      case 0xa5: { slot_t b = *--sp; slot_t a = *--sp; pc += a == b ? S2(pc + 1) : 3; break; }
      case 0xa6: { slot_t b = *--sp; slot_t a = *--sp; pc += a != b ? S2(pc + 1) : 3; break; }
      case 0xa7: pc += S2(pc + 1); break;
      case 0xa8: *sp++ = (slot_t)(pc + 3 - m->code); pc += S2(pc + 1); break;      // jsr
      case 0xa9: pc = m->code + lv[pc[1]]; break;                                   // ret
      case 0xaa: {
        const uint8_t* p = m->code + (((pc - m->code) + 4) & ~3);
        int32_t def = S4(p), lo = S4(p + 4), hi = S4(p + 8); int v = POPI();
        pc += (v < lo || v > hi) ? def : S4(p + 12 + (v - lo) * 4);
        break;
      }
      case 0xab: {
        const uint8_t* p = m->code + (((pc - m->code) + 4) & ~3);
        int32_t def = S4(p), n = S4(p + 4); int v = POPI();
        int32_t off = def;
        int lo = 0, hi = n - 1;
        while (lo <= hi) { int mid = (lo + hi) >> 1; int32_t k = S4(p + 8 + mid * 8); if (k == v) { off = S4(p + 12 + mid * 8); break; } if (k < v) lo = mid + 1; else hi = mid - 1; }
        pc += off; break;
      }
      case 0xac: case 0xad: case 0xae: case 0xaf: case 0xb0: case 0xb1: {   // returns
        int n = op == 0xb1 ? 0 : (op == 0xad || op == 0xaf) ? 2 : 1;
        slot_t r0 = n ? sp[-n] : 0, r1 = n == 2 ? sp[-1] : 0;
        if (f->lockObj) monitorExit(t, f->lockObj);
        int kind = FKIND(*f);
        if (kind == FK_CLINIT) { f->clinit->state = CS_INITED; f->clinit->initThread = nullptr; }
        t->nframes--;
        if (t->nframes == 0) { t->state = T_DEAD; return; }
        Frame* c = &t->frames[t->nframes - 1];
        if (kind == FK_NORMAL) {
          slot_t* d = c->sp; if (n) { d[0] = r0; if (n == 2) d[1] = r1; }
          c->sp = d + n; c->pc += invLen(c->pc);
        }
        LOAD();
        if (t->yieldNow) { t->yieldNow = false; SAVE(); return; }
        break;
      }
      case 0xb2: case 0xb3: {   // getstatic / putstatic
        SAVE();
        Field* fl = resField(t, cls, U2(pc + 1)); CHECKEXC();
        INIT(fl->cls);
        slot_t* s = &fl->cls->statics[fl->slot];
        if (op == 0xb2) { sp[0] = s[0]; if (fl->size == 2) sp[1] = s[1]; sp += fl->size; }
        else { sp -= fl->size; s[0] = sp[0]; if (fl->size == 2) s[1] = sp[1]; }
        pc += 3; break;
      }
      case 0xb4: {
        CpEntry& e = cp[U2(pc + 1)];
        Field* fl = e.resolved ? (Field*)e.p : (SAVE(), resField(t, cls, U2(pc + 1)));
        CHECKEXC();
        Obj* o = R(sp[-1]); if (!o) NPE();
        slot_t* s = fields(o) + fl->slot;
        sp[-1] = s[0]; if (fl->size == 2) *sp++ = s[1];
        pc += 3; break;
      }
      case 0xb5: {
        CpEntry& e = cp[U2(pc + 1)];
        Field* fl = e.resolved ? (Field*)e.p : (SAVE(), resField(t, cls, U2(pc + 1)));
        CHECKEXC();
        sp -= fl->size;
        Obj* o = R(sp[-1]); if (!o) { sp += fl->size; NPE(); }
        slot_t* s = fields(o) + fl->slot;
        s[0] = sp[0]; if (fl->size == 2) s[1] = sp[1];
        sp--; pc += 3; break;
      }
      case 0xb6: case 0xb7: case 0xb8: case 0xb9: {   // invokes
        SAVE();
        uint16_t idx = U2(pc + 1);
        Method* rm = resMethod(t, cls, idx); CHECKEXC();
        Method* tm = rm;
        slot_t* args = sp - rm->argSlots;
        if (op == 0xb8) {
          INIT(rm->cls);
        } else {
          Obj* recv = R(args[0]);
          if (!recv) NPE();
          if (op == 0xb6 || op == 0xb9) {
            if (rm->access & ACC_PRIVATE) tm = rm;
            else if (rm->vindex >= 0 && !(rm->cls->access & ACC_INTERFACE) && (size_t)rm->vindex < recv->cls->vtable.size() && recv->cls->vtable[rm->vindex]->name == rm->name)
              tm = recv->cls->vtable[rm->vindex];
            else {
              CpEntry& e = cp[idx];
              if (e.icCls == recv->cls) tm = e.icM;
              else {
                tm = virtualLookup(recv->cls, rm->name, rm->desc);
                if (!tm) { std::string s = std::string(recv->cls->name) + "." + rm->name; THROW("java/lang/AbstractMethodError", s.c_str()); }
                e.icCls = recv->cls; e.icM = tm;
              }
            }
          }
        }
        if (tm->access & ACC_ABSTRACT) { std::string s = std::string(tm->cls->name) + "." + tm->name; THROW("java/lang/AbstractMethodError", s.c_str()); }
        {
          Obj* lock = nullptr;
          if (tm->access & ACC_SYNCHRONIZED) {
            lock = (tm->access & ACC_STATIC) ? mirrorOf(tm->cls) : R(args[0]);
            if (!tryEnter(t, lock)) { t->state = T_MONITOR; t->monObj = lock; return; }
          }
          if (tm->access & ACC_NATIVE) {
            slot_t ret[2] = {0, 0};
            NRes r = tm->native(t, args, ret);
            if (lock) monitorExit(t, lock);
            if (r == N_RETRY) { f = &t->frames[t->nframes - 1]; return; }   // blocked: re-run later
            if (r == N_EXC) goto exc;
            sp = args;
            for (int i = 0; i < tm->retSlots; i++) *sp++ = ret[i];
            pc += invLen(pc); SAVE();
            if (t->deferred) {   // e.g. Class.newInstance: run the constructor now
              Method* dm = t->deferred; t->deferred = nullptr;
              slot_t* loc = sp; loc[0] = (slot_t)t->deferredThis; t->deferredThis = nullptr;
              if (!pushFrame(t, dm, loc, FK_DEFERRED, nullptr)) goto exc;
              LOAD();
            }
            if (t->state != T_RUN || t->yieldNow) { t->yieldNow = false; return; }
            break;
          }
          f->sp = args;   // args become the callee's locals
          if (!pushFrame(t, tm, args, FK_NORMAL, nullptr)) { f->sp = sp; if (lock) monitorExit(t, lock); goto exc; }
          t->frames[t->nframes - 1].lockObj = lock;
          LOAD();
        }
        break;
      }
      case 0xbb: {   // new
        SAVE();
        Class* k = resClass(t, cls, U2(pc + 1)); CHECKEXC();
        INIT(k);
        if (k->access & (ACC_INTERFACE | ACC_ABSTRACT)) THROW("java/lang/InstantiationError", k->name);
        Obj* o = newObject(k);
        if (!o) THROW("java/lang/OutOfMemoryError", nullptr);
        *sp++ = (slot_t)o; pc += 3; break;
      }
      case 0xbc: {
        int n = I(sp[-1]); if (n < 0) THROW("java/lang/NegativeArraySizeException", nullptr);
        static const char tc[] = "????ZCFDBSIJ";
        SAVE();
        Obj* a = newArray(tc[pc[1]], n);
        if (!a) THROW("java/lang/OutOfMemoryError", nullptr);
        sp[-1] = (slot_t)a; pc += 2; break;
      }
      case 0xbd: {
        int n = I(sp[-1]); if (n < 0) THROW("java/lang/NegativeArraySizeException", nullptr);
        SAVE();
        Class* k = resClass(t, cls, U2(pc + 1)); CHECKEXC();
        Class* ac = arrayClassOf(k);
        Obj* a = newArray(ac, n);
        if (!a) THROW("java/lang/OutOfMemoryError", nullptr);
        sp[-1] = (slot_t)a; pc += 3; break;
      }
      case 0xbe: { Obj* a = R(sp[-1]); if (!a) NPE(); sp[-1] = (uint32_t)alen(a); pc++; break; }
      case 0xbf: { Obj* e = R(sp[-1]); if (!e) NPE(); SAVE(); t->exc = e; goto exc; }
      case 0xc0: case 0xc1: {
        Obj* o = R(sp[-1]);
        SAVE();
        Class* k = resClass(t, cls, U2(pc + 1)); CHECKEXC();
        if (op == 0xc0) { if (o && !isSubclass(o->cls, k)) { std::string s = std::string(o->cls->name) + " -> " + k->name; THROW("java/lang/ClassCastException", s.c_str()); } }
        else sp[-1] = (o && isSubclass(o->cls, k)) ? 1 : 0;
        pc += 3; break;
      }
      case 0xc2: {
        Obj* o = R(sp[-1]); if (!o) NPE();
        if (!tryEnter(t, o)) { SAVE(); t->state = T_MONITOR; t->monObj = o; return; }
        sp--; pc++; break;
      }
      case 0xc3: {
        Obj* o = R(sp[-1]); if (!o) NPE();
        if (!monitorExit(t, o)) THROW("java/lang/IllegalMonitorStateException", nullptr);
        sp--; pc++; break;
      }
      case 0xc4: {   // wide
        uint8_t op2 = pc[1]; uint16_t idx = U2(pc + 2);
        switch (op2) {
          case 0x15: case 0x17: case 0x19: *sp++ = lv[idx]; break;
          case 0x16: case 0x18: sp[0] = lv[idx]; sp[1] = lv[idx + 1]; sp += 2; break;
          case 0x36: case 0x38: case 0x3a: lv[idx] = *--sp; break;
          case 0x37: case 0x39: sp -= 2; lv[idx] = sp[0]; lv[idx + 1] = sp[1]; break;
          case 0xa9: pc = m->code + lv[idx]; goto nextop;
          case 0x84: lv[idx] = (slot_t)(uint32_t)(I(lv[idx]) + S2(pc + 4)); pc += 6; goto nextop;
        }
        pc += 4; break;
      }
      case 0xc5: {   // multianewarray
        SAVE();
        Class* k = resClass(t, cls, U2(pc + 1)); CHECKEXC();
        int dims = pc[3];
        int32_t cnt[16];
        for (int i = 0; i < dims; i++) { cnt[i] = I(sp[-dims + i]); if (cnt[i] < 0) THROW("java/lang/NegativeArraySizeException", nullptr); }
        // build recursively (iteratively for 2-3 dims is typical)
        struct B { static Obj* make(Class* c, int32_t* n, int d) {
          Obj* a = newArray(c, n[0]);
          if (!a || d == 1) return a;
          for (int i = 0; i < n[0]; i++) {
            Obj* sub = make(c->comp, n + 1, d - 1);
            if (!sub) return nullptr;
            adata<Obj*>(a)[i] = sub;
          }
          return a;
        } };
        Obj* a = B::make(k, cnt, dims);
        if (!a) THROW("java/lang/OutOfMemoryError", nullptr);
        sp -= dims; *sp++ = (slot_t)a; pc += 4; break;
      }
      case 0xc6: { slot_t a = *--sp; pc += a == 0 ? S2(pc + 1) : 3; break; }
      case 0xc7: { slot_t a = *--sp; pc += a != 0 ? S2(pc + 1) : 3; break; }
      case 0xc8: pc += S4(pc + 1); break;
      case 0xc9: *sp++ = (slot_t)(pc + 5 - m->code); pc += S4(pc + 1); break;
      default: {
        char b[64]; snprintf(b, sizeof b, "opcode 0x%02x", op);
        THROW("java/lang/InternalError", b);
      }
    }
  nextop:;
    continue;
  exc:
    if (!handleException(t)) return;
    LOAD();
  }
  SAVE();
#undef LOAD
#undef SAVE
}

// ---------- scheduler ----------
static size_t rr;
static void wakeThreads() {
  int64_t tn = now();
  for (JThread* t : threads) {
    switch (t->state) {
      case T_SLEEP: if (t->wakeAt && tn >= t->wakeAt) t->state = T_RUN; break;
      case T_MONITOR: { auto it = mons.find(t->monObj); if (it == mons.end() || !it->second.owner) { t->state = T_RUN; t->monObj = nullptr; } break; }
      case T_WAIT:
        if (t->notified || (t->wakeAt && tn >= t->wakeAt)) {
          if (tryEnter(t, t->monObj, t->savedCount)) { t->state = T_RUN; t->monObj = nullptr; t->retryPhase = 2; }
        }
        break;
    }
  }
}
extern bool eventPending();
extern JThread* eventWaiter;

void runAll() {
  while (!exiting) {
    wakeThreads();
    if (eventWaiter && eventWaiter->state == T_SLEEP && eventPending()) eventWaiter->state = T_RUN;
    JThread* t = nullptr;
    bool alive = false;
    for (size_t i = 0; i < threads.size(); i++) {
      JThread* c = threads[(rr + i) % threads.size()];
      if (c->state != T_DEAD) alive = true;
      if (c->state == T_RUN) { t = c; rr = (rr + i + 1) % threads.size(); break; }
    }
    if (!alive) break;
    if (!t) {
      int64_t tn = now(), next = tn + 20;
      for (JThread* c : threads) if ((c->state == T_SLEEP || c->state == T_WAIT) && c->wakeAt && c->wakeAt < next) next = c->wakeAt;
      int ms = (int)(next - tn);
      if (ms > 0) host_wait(ms);
      continue;
    }
    cur = t;
    run(t, 4000);
    cur = nullptr;
    if (t->state == T_DEAD) {
      // drop finished threads (keep the list short)
      for (size_t i = 0; i < threads.size(); i++) if (threads[i] == t && t->nframes == 0) {
        if (t->jthread) fields(t->jthread)[thVm] = 0;
        threads.erase(threads.begin() + i);
        host_free_big(t->stack); host_free_big(t->frames); delete t;
        break;
      }
    }
  }
}

void interpInit() {
  tMessage = instFieldSlot(cThrowable, "message");
  tTrace = instFieldSlot(cThrowable, "trace");
  thVm = instFieldSlot(cThread, "vmThread");
  strSlots();
}
void fillTraceExt(JThread* t, Obj* o) { fillTrace(t, o); }
JThread* threadById(int id) { for (JThread* t : threads) if (t->id == id) return t; return nullptr; }
}  // namespace vm
