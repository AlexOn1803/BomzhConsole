// Class loading and linking: class path (zip/jar or directory), parsing, layout, vtables.
#include "vm.h"
#include "host.h"
#include "miniz.h"
#include <stdio.h>
#include <stdlib.h>
#include <unordered_map>
#include <unordered_set>
#include <map>

namespace vm {
std::vector<Class*> allClasses;
size_t classBytes;
static std::unordered_map<std::string, Class*> classes;
static std::unordered_set<std::string> strs;
static std::unordered_map<std::string, NativeFn> natives;
Class *cString, *cObject, *cClass, *cThread, *cThrowable;
extern void (*onFree)(Obj*);

const char* intern(const char* s, size_t n) { return strs.insert(std::string(s, n)).first->c_str(); }

// ---------- class path ----------
struct CpItem { bool zip; std::string dir; mz_zip_archive za; uint8_t* data; };
static std::vector<CpItem*> path;

static bool readFile(const char* fn, std::vector<uint8_t>& out) {
  FILE* f = fopen(fn, "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  out.resize(n); size_t r = n ? fread(out.data(), 1, n, f) : 0; fclose(f);
  return (long)r == n;
}

void addClassPathMem(const uint8_t* data, size_t n) {
  CpItem* it = new CpItem(); memset(&it->za, 0, sizeof(it->za));
  if (!mz_zip_reader_init_mem(&it->za, data, n, 0)) { printf("bad built-in zip\n"); delete it; return; }
  it->zip = true; path.push_back(it);
}
void addClassPath(const char* p) {
  CpItem* it = new CpItem(); memset(&it->za, 0, sizeof(it->za));
  size_t L = strlen(p);
  if (L > 4 && (!strcmp(p + L - 4, ".jar") || !strcmp(p + L - 4, ".zip"))) {
    // read entries straight from the file: the jar does not have to fit in RAM
    if (!mz_zip_reader_init_file(&it->za, p, 0)) { printf("cannot open zip %s\n", p); delete it; return; }
    it->zip = true;
  } else { it->zip = false; it->dir = p; }
  path.push_back(it);
}

static bool readEntry(CpItem* it, const char* name, std::vector<uint8_t>& out) {
  if (it->zip) {
    int i = mz_zip_reader_locate_file(&it->za, name, nullptr, 0);
    if (i < 0) return false;
    size_t n; void* d = mz_zip_reader_extract_to_heap(&it->za, i, &n, 0);
    if (!d) return false;
    out.assign((uint8_t*)d, (uint8_t*)d + n); mz_free(d);
    return true;
  }
  return readFile((it->dir + "/" + name).c_str(), out);
}

bool readResource(const char* name, std::vector<uint8_t>& out) {
  for (int i = (int)path.size() - 1; i >= 0; i--) if (readEntry(path[i], name, out)) return true;   // game jar first
  return false;
}

void registerNative(const char* key, NativeFn f) { natives[key] = f; }

// ---------- parsing ----------
struct Rd {
  const uint8_t* p; const uint8_t* e;
  uint8_t u1() { return *p++; }
  uint16_t u2() { uint16_t v = (p[0] << 8) | p[1]; p += 2; return v; }
  uint32_t u4() { uint32_t v = ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; p += 4; return v; }
};

static int descSlots(const char* d, int* ret, char* rtype) {
  int n = 0; d++;
  while (*d != ')') {
    if (*d == 'J' || *d == 'D') { n += 2; d++; }
    else {
      n++;
      while (*d == '[') d++;
      if (*d == 'L') while (*d != ';') d++;
      d++;
    }
  }
  d++;
  *rtype = *d;
  *ret = *d == 'V' ? 0 : (*d == 'J' || *d == 'D') ? 2 : 1;
  return n;
}

static NRes missingNative(JThread* t, slot_t*, slot_t*) { throwNew(t, "java/lang/Error", "native method missing"); return N_EXC; }
static void linkClass(Class* c);

static Class* parseClass(const char* name, std::vector<uint8_t>& buf) {
  Class* c = new Class(); memset((void*)c, 0, offsetof(Class, itfs));
  new (&c->itfs) std::vector<Class*>(); new (&c->vtable) std::vector<Method*>();
  new (&c->refSlots) std::vector<uint16_t>(); new (&c->staticRefs) std::vector<uint16_t>();
  c->mirror = nullptr; c->isArray = false; c->elem = 0; c->elemSize = 0; c->comp = nullptr; c->isImage = false; c->srcFile = nullptr;
  c->statics = nullptr; c->nstatics = 0; c->state = CS_LOADED; c->initThread = nullptr;
  c->bytes = (uint8_t*)host_alloc_big(buf.size()); memcpy(c->bytes, buf.data(), buf.size());
  classBytes += buf.size();
  Rd r{c->bytes, c->bytes + buf.size()};
  if (r.u4() != 0xCAFEBABE) { printf("bad class %s\n", name); return nullptr; }
  r.u2(); r.u2();
  c->ncp = r.u2();
  c->cp = (CpEntry*)calloc(c->ncp, sizeof(CpEntry));
  for (int i = 1; i < c->ncp; i++) {
    CpEntry& e = c->cp[i]; e.tag = r.u1();
    switch (e.tag) {
      case 1: { uint16_t n = r.u2(); e.p = (void*)intern((const char*)r.p, n); r.p += n; break; }
      case 3: case 4: e.v = r.u4(); break;
      case 5: case 6: e.v2 = r.u4(); e.v = r.u4(); i++; break;
      case 7: case 8: case 16: e.a = r.u2(); break;
      case 9: case 10: case 11: case 12: case 18: e.a = r.u2(); e.b = r.u2(); break;
      case 15: r.u1(); r.u2(); break;
      default: printf("bad cp tag %d in %s\n", e.tag, name); return nullptr;
    }
  }
  auto U = [&](uint16_t i) { return (const char*)c->cp[i].p; };
  c->access = r.u2();
  uint16_t thisIdx = r.u2(); c->name = U(c->cp[thisIdx].a);
  uint16_t superIdx = r.u2();
  const char* superName = superIdx ? U(c->cp[superIdx].a) : nullptr;
  uint16_t ni = r.u2();
  std::vector<const char*> itfNames;
  for (int i = 0; i < ni; i++) itfNames.push_back(U(c->cp[r.u2()].a));
  c->nfields = r.u2();
  c->fields = (Field*)calloc(c->nfields ? c->nfields : 1, sizeof(Field));
  std::vector<std::pair<Field*, uint16_t>> constVals;
  for (int i = 0; i < c->nfields; i++) {
    Field& f = c->fields[i]; f.cls = c; f.access = r.u2(); f.name = U(r.u2()); f.desc = U(r.u2());
    f.size = (f.desc[0] == 'J' || f.desc[0] == 'D') ? 2 : 1;
    uint16_t na = r.u2();
    for (int k = 0; k < na; k++) {
      const char* an = U(r.u2()); uint32_t len = r.u4();
      if (!strcmp(an, "ConstantValue")) { Rd q{r.p, r.p + len}; constVals.push_back({&f, q.u2()}); }
      r.p += len;
    }
  }
  c->nmethods = r.u2();
  c->methods = (Method*)calloc(c->nmethods ? c->nmethods : 1, sizeof(Method));
  for (int i = 0; i < c->nmethods; i++) {
    Method& m = c->methods[i]; m.cls = c; m.access = r.u2(); m.name = U(r.u2()); m.desc = U(r.u2()); m.vindex = -1;
    int rs; m.argSlots = descSlots(m.desc, &rs, &m.retType) + ((m.access & ACC_STATIC) ? 0 : 1); m.retSlots = rs;
    uint16_t na = r.u2();
    for (int k = 0; k < na; k++) {
      const char* an = U(r.u2()); uint32_t len = r.u4();
      if (!strcmp(an, "Code")) {
        Rd q{r.p, r.p + len};
        m.maxStack = q.u2(); m.maxLocals = q.u2(); m.codeLen = q.u4(); m.code = q.p; q.p += m.codeLen;
        m.nex = q.u2();
        m.ex = m.nex ? (ExEntry*)malloc(sizeof(ExEntry) * m.nex) : nullptr;
        for (int j = 0; j < m.nex; j++) { m.ex[j].start = q.u2(); m.ex[j].end = q.u2(); m.ex[j].handler = q.u2(); m.ex[j].type = q.u2(); }
        uint16_t ca = q.u2();
        for (int j = 0; j < ca; j++) {
          const char* cn = U(q.u2()); uint32_t cl = q.u4();
          if (!strcmp(cn, "LineNumberTable")) { m.nlines = (q.p[0] << 8) | q.p[1]; m.lineTab = q.p + 2; }
          q.p += cl;
        }
      }
      r.p += len;
    }
    if (m.maxLocals < m.argSlots) m.maxLocals = m.argSlots;
    if (m.access & ACC_NATIVE) {
      std::string key = std::string(c->name) + "." + m.name + m.desc;
      auto it = natives.find(key);
      if (it != natives.end()) m.native = it->second;
      else { printf("warning: no native %s\n", key.c_str()); m.native = missingNative; }
    }
  }
  uint16_t na = r.u2();
  for (int k = 0; k < na; k++) {
    const char* an = U(r.u2()); uint32_t len = r.u4();
    if (!strcmp(an, "SourceFile")) { Rd q{r.p, r.p + len}; c->srcFile = U(q.u2()); }
    r.p += len;
  }
  classes[c->name] = c;                         // register before resolving supers (cycles are impossible)
  if (superName) { c->super = findClass(superName); if (!c->super) { printf("missing super %s of %s\n", superName, name); return nullptr; } }
  for (const char* in : itfNames) { Class* ic = findClass(in); if (ic) c->itfs.push_back(ic); else printf("missing interface %s\n", in); }
  // static constant values are stored now (strings are created at init time)
  linkClass(c);
  for (auto& cv : constVals) {
    Field* f = cv.first; if (!(f->access & ACC_STATIC)) continue;
    CpEntry& e = c->cp[cv.second];
    if (e.tag == 3 || e.tag == 4) c->statics[f->slot] = e.v;
    else if (e.tag == 5 || e.tag == 6) putL(&c->statics[f->slot], (int64_t)(((uint64_t)e.v2 << 32) | e.v));
    else if (e.tag == 8) { c->statics[f->slot] = (slot_t)(cv.second | 0x80000000u); }   // marker, filled at init
  }
  allClasses.push_back(c);
  return c;
}

static void linkClass(Class* c) {
  Class* s = c->super;
  c->instSlots = s ? s->instSlots : 0;
  if (s) c->refSlots = s->refSlots;
  c->nstatics = 0;
  for (int i = 0; i < c->nfields; i++) {
    Field& f = c->fields[i];
    if (f.access & ACC_STATIC) { f.slot = c->nstatics; c->nstatics += f.size; if (f.isRef()) c->staticRefs.push_back(f.slot); }
    else { f.slot = c->instSlots; c->instSlots += f.size; if (f.isRef()) c->refSlots.push_back(f.slot); }
  }
  c->statics = (slot_t*)calloc(c->nstatics ? c->nstatics : 1, sizeof(slot_t));
  if (s) c->vtable = s->vtable;
  if (!(c->access & ACC_INTERFACE)) {
    for (int i = 0; i < c->nmethods; i++) {
      Method& m = c->methods[i];
      if ((m.access & (ACC_STATIC | ACC_PRIVATE)) || m.name[0] == '<') continue;
      int idx = -1;
      for (size_t k = 0; k < c->vtable.size(); k++) if (c->vtable[k]->name == m.name && c->vtable[k]->desc == m.desc) { idx = (int)k; break; }
      if (idx < 0) { idx = (int)c->vtable.size(); c->vtable.push_back(&m); } else c->vtable[idx] = &m;
      m.vindex = idx;
    }
  }
  if (!strcmp(c->name, "javax/microedition/lcdui/Image")) c->isImage = true;
}

Class* arrayClassOf(Class* e) {
  std::string n = "[";
  if (e->isArray) n += e->name; else { n += "L"; n += e->name; n += ";"; }
  return findClass(n.c_str());
}

static Class* makeArrayClass(const char* name) {
  Class* c = new Class(); memset((void*)c, 0, offsetof(Class, itfs));
  new (&c->itfs) std::vector<Class*>(); new (&c->vtable) std::vector<Method*>();
  new (&c->refSlots) std::vector<uint16_t>(); new (&c->staticRefs) std::vector<uint16_t>();
  c->mirror = nullptr; c->comp = nullptr; c->isImage = false; c->srcFile = nullptr;
  c->name = intern(name); c->isArray = true; c->super = cObject; c->vtable = cObject->vtable;
  c->access = ACC_PUBLIC | ACC_FINAL | ACC_ABSTRACT; c->state = CS_INITED;
  c->statics = (slot_t*)calloc(1, sizeof(slot_t)); c->nstatics = 0;
  char e = name[1]; c->elem = e;
  switch (e) {
    case 'Z': case 'B': c->elemSize = 1; break;
    case 'C': case 'S': c->elemSize = 2; break;
    case 'I': case 'F': c->elemSize = 4; break;
    case 'J': case 'D': c->elemSize = 8; break;
    case 'L': { std::string cn(name + 2, strlen(name) - 3); c->comp = findClass(cn.c_str()); c->elemSize = sizeof(Obj*); if (!c->comp) return nullptr; break; }
    case '[': c->comp = findClass(name + 1); c->elemSize = sizeof(Obj*); if (!c->comp) return nullptr; break;
    default: return nullptr;
  }
  classes[c->name] = c;
  allClasses.push_back(c);
  return c;
}

Class* findClass(const char* name) {
  auto it = classes.find(name);
  if (it != classes.end()) return it->second;
  if (name[0] == '[') return makeArrayClass(name);
  std::vector<uint8_t> b;
  std::string fn = std::string(name) + ".class";
  bool ok = false;
  for (CpItem* p : path) if (readEntry(p, fn.c_str(), b)) { ok = true; break; }   // runtime first
  if (!ok) return nullptr;
  return parseClass(name, b);
}

Obj* mirrorOf(Class* c) {
  if (!c->mirror) {
    Obj* m = alloc(cClass, sizeof(Obj) + sizeof(slot_t) * (cClass->instSlots + 1));
    fields(m)[cClass->instSlots] = (slot_t)c;
    c->mirror = m;
  }
  return c->mirror;
}
Class* classFromMirror(Obj* m) { return (Class*)fields(m)[cClass->instSlots]; }

bool isSubclass(Class* a, Class* b) {
  if (a == b || b == cObject) return true;
  if (a->isArray) {
    if (!b->isArray) return false;
    if (a->comp && b->comp) return isSubclass(a->comp, b->comp);
    return a->elem == b->elem && !a->comp && !b->comp;
  }
  for (Class* k = a; k; k = k->super) {
    if (k == b) return true;
    for (Class* i : k->itfs) if (isSubclass(i, b)) return true;
  }
  return false;
}
bool instanceOf(Obj* o, Class* c) { return o && isSubclass(o->cls, c); }

Method* findMethod(Class* c, const char* name, const char* desc) {
  name = intern(name); desc = intern(desc);
  for (Class* k = c; k; k = k->super) {
    for (int i = 0; i < k->nmethods; i++) if (k->methods[i].name == name && k->methods[i].desc == desc) return &k->methods[i];
  }
  // interfaces (abstract methods inherited only through an interface)
  for (Class* k = c; k; k = k->super)
    for (Class* i : k->itfs) { Method* m = findMethod(i, name, desc); if (m) return m; }
  return nullptr;
}
Method* virtualLookup(Class* c, const char* name, const char* desc) {
  for (Method* m : c->vtable) if (m->name == name && m->desc == desc) return m;
  return nullptr;
}
Field* findField(Class* c, const char* name, const char* desc) {
  for (Class* k = c; k; k = k->super) {
    for (int i = 0; i < k->nfields; i++) if (k->fields[i].name == name && k->fields[i].desc == desc) return &k->fields[i];
    for (Class* in : k->itfs) { Field* f = findField(in, name, desc); if (f) return f; }
  }
  return nullptr;
}
int instFieldSlot(Class* c, const char* name) {
  name = intern(name);
  for (Class* k = c; k; k = k->super) for (int i = 0; i < k->nfields; i++)
    if (k->fields[i].name == name && !(k->fields[i].access & ACC_STATIC)) return k->fields[i].slot;
  return -1;
}
}  // namespace vm
