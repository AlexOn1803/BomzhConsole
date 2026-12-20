// bzjvm — a small Java ME (CLDC 1.1 / MIDP 2.0) virtual machine for the BomzhConsole.
// Portable C++: runs on a PC (headless test host) and on ESP32-S3 with PSRAM.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <vector>
#include <string>

typedef uintptr_t slot_t;          // one JVM stack/local/field slot
struct Class; struct Method; struct Field; struct JThread;

// ---------- objects ----------
struct Obj {                       // every heap block starts with this
  uint32_t size;                   // block size in bytes (header included)
  uint32_t flags;                  // GC bits
  Class*   cls;
};
struct Arr : Obj { int32_t length; };
enum { OF_MARK = 1, OF_FREE = 2 };

static inline size_t arrDataOff() { return (sizeof(Arr) + 7) & ~(size_t)7; }
template <class T> static inline T* adata(Obj* a) { return (T*)((char*)a + arrDataOff()); }
static inline int32_t alen(Obj* a) { return ((Arr*)a)->length; }
static inline slot_t* fields(Obj* o) { return (slot_t*)((char*)o + sizeof(Obj)); }

static inline int64_t getL(const slot_t* p) { return (int64_t)((uint64_t)(uint32_t)p[0] | ((uint64_t)(uint32_t)p[1] << 32)); }
static inline void putL(slot_t* p, int64_t v) { p[0] = (slot_t)(uint32_t)v; p[1] = (slot_t)(uint32_t)((uint64_t)v >> 32); }
static inline float  getF(const slot_t* p) { uint32_t u = (uint32_t)p[0]; float f; memcpy(&f, &u, 4); return f; }
static inline void   putF(slot_t* p, float f) { uint32_t u; memcpy(&u, &f, 4); p[0] = u; }
static inline double getD(const slot_t* p) { int64_t l = getL(p); double d; memcpy(&d, &l, 8); return d; }
static inline void   putD(slot_t* p, double d) { int64_t l; memcpy(&l, &d, 8); putL(p, l); }
static inline int32_t I(slot_t s) { return (int32_t)(uint32_t)s; }
static inline Obj* R(slot_t s) { return (Obj*)s; }

// ---------- classes ----------
enum { ACC_PUBLIC = 1, ACC_PRIVATE = 2, ACC_STATIC = 8, ACC_FINAL = 0x10, ACC_SYNCHRONIZED = 0x20,
       ACC_NATIVE = 0x100, ACC_INTERFACE = 0x200, ACC_ABSTRACT = 0x400 };

// Native methods: args[0] is 'this' for instance methods. Result goes to ret (2 slots for long/double).
enum NRes { N_OK = 0, N_EXC = 1, N_RETRY = 2 };   // N_RETRY: the call runs again later (thread blocked)
typedef NRes (*NativeFn)(JThread* t, slot_t* args, slot_t* ret);

struct ExEntry { uint16_t start, end, handler, type; };

struct Method {
  Class* cls;
  const char* name;                // interned
  const char* desc;                // interned
  uint16_t access;
  uint16_t maxStack, maxLocals;
  uint16_t argSlots;               // including 'this'
  uint8_t  retSlots;               // 0, 1, 2
  char     retType;                // first char of the return descriptor
  int      vindex;                 // vtable index, -1 = none
  const uint8_t* code; uint32_t codeLen;
  ExEntry* ex; uint16_t nex;
  const uint8_t* lineTab; uint16_t nlines;
  NativeFn native;
};

struct Field {
  Class* cls;
  const char* name; const char* desc;
  uint16_t access;
  uint16_t slot;                   // instance: index in fields(); static: index in cls->statics
  uint8_t  size;                   // 1 or 2 slots
  bool isRef() const { return desc[0] == 'L' || desc[0] == '['; }
};

struct CpEntry { uint8_t tag; uint8_t resolved; uint16_t a, b; void* p; uint32_t v, v2; Class* icCls; Method* icM; };

enum ClassState { CS_LOADED, CS_INITING, CS_INITED };

struct Class {
  const char* name;                // interned, internal form (java/lang/String, [I)
  Class* super; std::vector<Class*> itfs;
  uint16_t access;
  uint8_t* bytes;                  // class file (kept: code points into it)
  CpEntry* cp; uint16_t ncp;
  Field* fields; uint16_t nfields;
  Method* methods; uint16_t nmethods;
  std::vector<Method*> vtable;
  uint16_t instSlots;              // slots in an instance
  std::vector<uint16_t> refSlots;  // instance slots holding references (incl. inherited)
  slot_t* statics; uint16_t nstatics;
  std::vector<uint16_t> staticRefs;
  int state; JThread* initThread;
  Obj* mirror;                     // java.lang.Class object
  // arrays
  bool isArray; char elem;         // elem: 'B','C','I',... or 'L' / '[' for references
  uint8_t elemSize; Class* comp;
  bool isImage;                    // javax/microedition/lcdui/Image: frees native pixels on GC
  const char* srcFile;
};

// ---------- threads ----------
enum TState { T_RUN, T_SLEEP, T_MONITOR, T_WAIT, T_DEAD };

struct Frame {
  Method* m;
  const uint8_t* pc;
  slot_t* locals;
  slot_t* sp;
  Class* clinit;                   // non-null: this frame runs <clinit> of this class
  Obj* lockObj;                    // synchronized method monitor
};

struct JThread {
  int id;
  Obj* jthread;                    // java.lang.Thread
  slot_t* stack; slot_t* stackEnd;
  Frame* frames; int nframes, maxFrames;
  int state;
  int64_t wakeAt;                  // T_SLEEP / timed T_WAIT (0 = forever)
  Obj* monObj;                     // T_MONITOR: wants this; T_WAIT: waits on this
  int savedCount;                  // T_WAIT: monitor recursion to restore
  bool notified;
  int retryPhase;                  // used by blocking natives (0 = first call)
  Obj* exc;                        // pending exception (set by natives / VM)
  Method* deferred; Obj* deferredThis;   // run after a native returns (Class.newInstance)
  bool yieldNow;
};

// ---------- VM API ----------
namespace vm {
  extern std::vector<JThread*> threads;
  extern JThread* cur;
  extern bool exiting;

  const char* intern(const char* s, size_t n);
  inline const char* intern(const char* s) { return intern(s, strlen(s)); }

  // heap
  void heapInit(size_t bytes);
  Obj* alloc(Class* c, size_t bytes);           // zeroed
  Obj* newObject(Class* c);
  Obj* newArray(Class* arrCls, int32_t n);
  Obj* newArray(char elem, int32_t n);          // primitive arrays: 'B','C','I',...
  void gc();
  size_t heapFree(); size_t heapTotal();
  void addRoot(Obj** p); void removeRoot(Obj** p);
  bool isObj(void* p);

  // classes
  void addClassPath(const char* zipOrDir);
  void addClassPathMem(const uint8_t* zip, size_t n);
  Class* findClass(const char* name);           // loads; null if missing
  Class* arrayClassOf(Class* elem);
  Class* classFromMirror(Obj* m);
  Obj* mirrorOf(Class* c);
  bool isSubclass(Class* a, Class* b);         // a assignable to b
  bool instanceOf(Obj* o, Class* c);
  Method* findMethod(Class* c, const char* name, const char* desc);   // searches supers
  Field* findField(Class* c, const char* name, const char* desc);
  Method* virtualLookup(Class* c, const char* name, const char* desc);
  bool readResource(const char* name, std::vector<uint8_t>& out);
  void registerNative(const char* key, NativeFn f);   // "java/lang/Math.sin(D)D"
  int  instFieldSlot(Class* c, const char* name);

  // strings
  Obj* newString(const char* utf8);
  Obj* newString(const uint16_t* s, int n);
  Obj* internString(Obj* s);
  std::string toUtf8(Obj* s);
  extern Class *cString, *cObject, *cClass, *cThread, *cThrowable;

  // exceptions
  void throwNew(JThread* t, const char* cls, const char* msg = nullptr);
  Obj* makeThrowable(const char* cls, const char* msg);

  // threads & execution
  JThread* newThread(Obj* jthread);
  void pushCall(JThread* t, Method* m, const slot_t* args);   // start running m in t
  void runAll();                                // scheduler loop until exit
  void monitorEnterOrBlock(JThread* t, Obj* o, bool* acquired);
  bool monitorExit(JThread* t, Obj* o);
  int64_t now();
  void notify(Obj* o, bool all);
  NRes wait(JThread* t, Obj* o, int64_t ms);
  void printStack(Obj* throwable);
}
void registerLangNatives();
void registerMidpNatives();
