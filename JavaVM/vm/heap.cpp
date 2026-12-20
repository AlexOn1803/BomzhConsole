// Heap: one arena, first-fit free list, non-moving mark & sweep.
// Roots: Java stacks and the C stack are scanned conservatively (any word that is the start
// of a live block counts), statics/mirrors/interned strings precisely.
#include "vm.h"
#include "host.h"
#include <stdlib.h>
#include <setjmp.h>
#include <unordered_map>

namespace vm {
static uint8_t* H; static size_t HN;            // arena
static uint8_t* startBits;                       // 1 bit per 8 bytes: an allocated block starts here
struct FreeBlk { uint32_t size, flags; FreeBlk* next; };
static FreeBlk* freeList;
static size_t freeBytes;
static std::vector<Obj**> extraRoots;
void* cStackBase;
extern std::vector<Class*> allClasses;
extern std::unordered_map<std::u16string, Obj*> internTab;
void (*onFree)(Obj*) = nullptr;

static inline void setBit(void* p) { size_t i = ((uint8_t*)p - H) >> 3; startBits[i >> 3] |= 1 << (i & 7); }
static inline void clrBit(void* p) { size_t i = ((uint8_t*)p - H) >> 3; startBits[i >> 3] &= ~(1 << (i & 7)); }
static inline bool getBit(void* p) { size_t i = ((uint8_t*)p - H) >> 3; return startBits[i >> 3] & (1 << (i & 7)); }

bool isObj(void* p) {
  if ((uint8_t*)p < H || (uint8_t*)p >= H + HN || ((uintptr_t)p & 7)) return false;
  return getBit(p);
}

void heapInit(size_t bytes) {
  HN = bytes & ~(size_t)7;
  H = (uint8_t*)host_alloc_big(HN + 8);
  H = (uint8_t*)(((uintptr_t)H + 7) & ~(uintptr_t)7);
  startBits = (uint8_t*)calloc(HN / 64 + 1, 1);
  freeList = (FreeBlk*)H; freeList->size = (uint32_t)HN; freeList->flags = OF_FREE; freeList->next = nullptr;
  freeBytes = HN;
}
size_t heapFree() { return freeBytes; }
size_t heapTotal() { return HN; }
void addRoot(Obj** p) { extraRoots.push_back(p); }
void removeRoot(Obj** p) { for (size_t i = 0; i < extraRoots.size(); i++) if (extraRoots[i] == p) { extraRoots.erase(extraRoots.begin() + i); return; } }

static Obj* tryAlloc(size_t n) {
  FreeBlk** pp = &freeList;
  for (FreeBlk* b = freeList; b; pp = &b->next, b = b->next) {
    if (b->size < n) continue;
    if (b->size - n >= 24) {             // split: keep the tail free
      FreeBlk* rest = (FreeBlk*)((uint8_t*)b + n);
      rest->size = b->size - (uint32_t)n; rest->flags = OF_FREE; rest->next = b->next;
      *pp = rest;
    } else { n = b->size; *pp = b->next; }
    freeBytes -= n;
    memset(b, 0, n);
    Obj* o = (Obj*)b; o->size = (uint32_t)n; o->flags = 0;
    setBit(o);
    return o;
  }
  return nullptr;
}

static Obj* oomError;
Obj* alloc(Class* c, size_t bytes) {
  size_t n = (bytes + 7) & ~(size_t)7;
  if (n < 24) n = 24;
  Obj* o = tryAlloc(n);
  if (!o) { gc(); o = tryAlloc(n); }
  if (!o) return nullptr;
  o->cls = c;
  return o;
}

// ---------- marking ----------
static std::vector<Obj*> mstack;
static inline void markRef(void* p) {
  if (!p || !isObj(p)) return;
  Obj* o = (Obj*)p;
  if (o->flags & OF_MARK) return;
  o->flags |= OF_MARK;
  mstack.push_back(o);
}
static void scanRange(void* a, void* b) {      // conservative
  uintptr_t lo = (uintptr_t)a & ~(uintptr_t)(sizeof(void*) - 1), hi = (uintptr_t)b;
  if (lo > hi) { uintptr_t t = lo; lo = hi; hi = t; }
  for (uintptr_t p = lo; p + sizeof(void*) <= hi; p += sizeof(void*)) markRef(*(void**)p);
}
static void drain() {
  while (!mstack.empty()) {
    Obj* o = mstack.back(); mstack.pop_back();
    Class* c = o->cls;
    if (!c) continue;
    if (c->isArray) {
      if (c->elem == 'L' || c->elem == '[') { Obj** d = adata<Obj*>(o); for (int32_t i = 0, n = alen(o); i < n; i++) markRef(d[i]); }
    } else {
      slot_t* f = fields(o);
      for (uint16_t s : c->refSlots) markRef((void*)f[s]);
    }
  }
}

static void __attribute__((noinline)) scanCStack() {
  jmp_buf jb; setjmp(jb);                       // spill registers onto the stack
  volatile int here = 0;
  scanRange((void*)&here, cStackBase);
  scanRange(&jb, (char*)&jb + sizeof(jb));
}

static void markAll() {
  for (JThread* t : threads) {
    if (t->state == T_DEAD) continue;
    markRef(t->jthread); markRef(t->exc); markRef(t->monObj); markRef(t->deferredThis);
    if (t->nframes > 0) {
      Frame& top = t->frames[t->nframes - 1];
      slot_t* end = top.locals + top.m->maxLocals + top.m->maxStack + 2; if (end < top.sp) end = top.sp; if (end > t->stackEnd) end = t->stackEnd;
      scanRange(t->stack, end);
    }
    for (int i = 0; i < t->nframes; i++) markRef(t->frames[i].lockObj);
  }
  for (Class* c : allClasses) {
    markRef(c->mirror);
    for (uint16_t s : c->staticRefs) markRef((void*)c->statics[s]);
    for (int i = 1; i < c->ncp; i++) if (c->cp[i].tag == 8 && c->cp[i].resolved) markRef(c->cp[i].p);
  }
  for (auto& e : internTab) markRef(e.second);
  for (Obj** r : extraRoots) markRef(*r);
  markRef(oomError);
  drain();
  scanCStack();
  drain();
}

extern void sweepMonitors();
void gc() {
  markAll();
  sweepMonitors();
  // sweep + coalesce, rebuilding the free list in address order
  freeList = nullptr; FreeBlk** tail = &freeList; freeBytes = 0;
  uint8_t* p = H; FreeBlk* run = nullptr;
  while (p < H + HN) {
    Obj* o = (Obj*)p; uint32_t sz = o->size;
    bool dead = (o->flags & OF_FREE) || !(o->flags & OF_MARK);
    if (!(o->flags & OF_FREE) && !(o->flags & OF_MARK)) {
      if (onFree && o->cls && o->cls->isImage) onFree(o);
      clrBit(o);
    }
    if (dead) {
      if (run) run->size += sz;
      else { run = (FreeBlk*)o; run->size = sz; run->flags = OF_FREE; run->next = nullptr; *tail = run; tail = &run->next; }
      freeBytes += sz;
    } else { o->flags &= ~OF_MARK; run = nullptr; }
    p += sz;
  }
}

void heapSetOom(Obj* o) { oomError = o; }
}  // namespace vm
