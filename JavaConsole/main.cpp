// BomzhConsole Java — J2ME (MIDP 2.0) games on ESP32-S3 SuperMini.
// Jars live on the SD card in /java. The menu lists them; the chosen one runs in the bzjvm virtual machine.
// Buttons in a game:  ◀▲▼▶ — arrows,  OK — fire (5),
//                     Back tap — left soft key, Back hold ½ s — right soft key, Back hold 2 s — leave the game.
#include <Arduino.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <dirent.h>
#include <sys/stat.h>
#include <deque>
#include <algorithm>
#include "BomzhCore.h"
#include "vm.h"
#include "host.h"
#include "miniz.h"
#include "rt_jar.h"

const uint8_t* rtJarData = RT_JAR;
size_t rtJarSize = sizeof(RT_JAR);
namespace vm { bool boot(const char*, const char*, size_t, const char*, const char*); extern void* cStackBase; }
bool pngDecode(const uint8_t* d, size_t n, int* W, int* H, uint16_t** px, uint8_t** alpha, uint8_t** ix, uint16_t** pal565, uint8_t** palA, int* npal);

static std::string saveDir;           // /sd/java/save/<game>
static std::string jarPath;

// ---------- host services ----------
void* host_alloc_big(size_t n) {
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(n);
}
void host_free_big(void* p) { free(p); }
int64_t host_millis() { return (int64_t)(esp_timer_get_time() / 1000); }
void host_log(const char* s) { Serial.print(s); }
void host_tone(int hz, int ms) { tone2(hz, ms); }
void host_vibrate(int) {}
void host_exit() { esp_restart(); }

static std::string savePath(const char* name) { return saveDir + "/" + name; }
bool host_load(const char* name, std::vector<uint8_t>& out) {
  FILE* f = fopen(savePath(name).c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); out.resize(n);
  bool ok = fread(out.data(), 1, n, f) == (size_t)n; fclose(f); return ok;
}
bool host_save(const char* name, const uint8_t* d, size_t n) {
  std::string p = savePath(name), tmp = p + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb"); if (!f) return false;
  bool ok = fwrite(d, 1, n, f) == n; fclose(f);
  if (ok) { remove(p.c_str()); ok = rename(tmp.c_str(), p.c_str()) == 0; }
  return ok;
}
bool host_remove(const char* name) { return remove(savePath(name).c_str()) == 0; }
void host_list(std::vector<std::string>& names) {
  DIR* d = opendir(saveDir.c_str()); if (!d) return;
  while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
  closedir(d);
}

// The game's picture goes into the console framebuffer (centred if it is smaller than the screen).
static int lastW, lastH;
void host_present(const uint16_t* px, int w, int h) {
  if (w != lastW || h != lastH) { memset(gfx::fb, 0, sizeof(uint16_t) * gfx::W * gfx::H); lastW = w; lastH = h; }
  int ox = (gfx::W - w) / 2, oy = (gfx::H - h) / 2;
  int sx = ox < 0 ? -ox : 0, sy = oy < 0 ? -oy : 0;
  int cw = std::min(w - sx, gfx::W), ch = std::min(h - sy, gfx::H);
  if (ox < 0) ox = 0; if (oy < 0) oy = 0;
  for (int y = 0; y < ch; y++) memcpy(gfx::fb + (oy + y) * gfx::W + ox, px + (sy + y) * w + sx, cw * 2);
  present();
}

// ---------- buttons → J2ME key events ----------
static const uint8_t PINS[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
static const int CODES[5] = {-1, -2, -3, -4, -5};
static std::deque<int> evq;
static bool held[6]; static uint32_t changedAt[6], pressedAt[6], repeatAt[6];
static bool backLongDone;
static bool exitDialog();

static void scanButtons() {
  uint32_t t = millis();
  for (int i = 0; i < 6; i++) {
    bool down = digitalRead(PINS[i]) == LOW;
    if (down != held[i] && t - changedAt[i] >= 12) {   // debounce
      held[i] = down; changedAt[i] = t;
      if (i < 5) {
        evq.push_back((down ? 0x10000 : 0x20000) | (CODES[i] & 0xffff));
        if (down) { pressedAt[i] = t; repeatAt[i] = t + 400; }
      } else if (down) { pressedAt[i] = t; backLongDone = false; }
      else if (!backLongDone) {                        // Back released: soft keys
        int code = (t - pressedAt[i] < 500) ? -6 : -7;
        evq.push_back(0x10000 | (code & 0xffff)); evq.push_back(0x20000 | (code & 0xffff));
      }
    }
    if (held[i] && i < 5 && t >= repeatAt[i]) { evq.push_back(0x30000 | (CODES[i] & 0xffff)); repeatAt[i] = t + 90; }
  }
  if (held[5] && !backLongDone && t - pressedAt[5] >= 2000) {
    backLongDone = true;
    if (exitDialog()) esp_restart();
  }
}
static bool anyChange() {
  for (int i = 0; i < 6; i++) if ((digitalRead(PINS[i]) == LOW) != held[i]) return true;
  return false;
}
int host_poll_event() {
  scanButtons();
  if (evq.empty()) return 0;
  int e = evq.front(); evq.pop_front(); return e;
}
void host_wait(int ms) {
  uint32_t end = millis() + ms;
  while ((int32_t)(millis() - end) < 0) {
    if (anyChange()) return;
    vTaskDelay(1);
  }
}

static bool exitDialog() {
  static uint16_t* saved = (uint16_t*)host_alloc_big(gfx::W * gfx::H * 2);
  const size_t nb = gfx::W * gfx::H * 2;
  memcpy(saved, gfx::fb, nb);
  inputClear();
  bool yes = confirmExit();
  memcpy(gfx::fb, saved, nb);
  present();
  for (int i = 0; i < 6; i++) held[i] = digitalRead(PINS[i]) == LOW;   // ignore buttons used in the dialog
  evq.clear();
  return yes;
}

// ---------- jar list ----------
struct Jar { std::string file, name, vendor; uint16_t* icon = nullptr; int iw = 0, ih = 0; };
static std::vector<Jar> jars;

static std::string manifestValue(const std::string& mf, const char* key) {
  size_t p = 0, kl = strlen(key);
  while (p < mf.size()) {
    size_t e = mf.find('\n', p); if (e == std::string::npos) e = mf.size();
    std::string l = mf.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back();
    if (l.compare(0, kl, key) == 0 && l.size() > kl && l[kl] == ':') { l = l.substr(kl + 1); while (!l.empty() && l[0] == ' ') l.erase(0, 1); return l; }
    p = e + 1;
  }
  return "";
}
static void readJarInfo(Jar& j) {
  mz_zip_archive za; memset(&za, 0, sizeof za);
  j.name = j.file.substr(0, j.file.size() - 4);
  if (!mz_zip_reader_init_file(&za, ("/sd/java/" + j.file).c_str(), 0)) return;
  size_t n; char* mf = (char*)mz_zip_reader_extract_file_to_heap(&za, "META-INF/MANIFEST.MF", &n, 0);
  if (mf) {
    std::string s(mf, n); mz_free(mf);
    std::string nm = manifestValue(s, "MIDlet-Name"); if (!nm.empty()) j.name = nm;
    j.vendor = manifestValue(s, "MIDlet-Vendor");
    std::string ic = manifestValue(s, "MIDlet-Icon");
    if (ic.empty()) { std::string m1 = manifestValue(s, "MIDlet-1"); size_t c1 = m1.find(','), c2 = m1.rfind(','); if (c1 != std::string::npos && c2 > c1) ic = m1.substr(c1 + 1, c2 - c1 - 1); }
    while (!ic.empty() && ic[0] == ' ') ic.erase(0, 1); while (!ic.empty() && ic.back() == ' ') ic.pop_back();
    if (!ic.empty() && ic[0] == '/') ic.erase(0, 1);
    if (!ic.empty()) {
      uint8_t* png = (uint8_t*)mz_zip_reader_extract_file_to_heap(&za, ic.c_str(), &n, 0);
      if (png) {
        int w, h, np; uint16_t* px; uint8_t* al; uint8_t* ix = nullptr; uint16_t* pal; uint8_t* pa;
        if (pngDecode(png, n, &w, &h, &px, &al, nullptr, nullptr, nullptr, nullptr) && w <= 48 && h <= 48) {
          // flatten onto the menu background
          for (int i = 0; i < w * h; i++) if (al && al[i] < 128) px[i] = pal::PANEL;
          j.icon = px; j.iw = w; j.ih = h; free(al);
        }
        (void)ix; (void)pal; (void)pa; (void)np;
        mz_free(png);
      }
    }
  }
  mz_zip_reader_end(&za);
}
static void scanJars() {
  DIR* d = opendir("/sd/java");
  if (!d) { mkdir("/sd/java", 0755); return; }
  while (dirent* e = readdir(d)) {
    std::string n = e->d_name;
    if (n.size() > 4 && n[0] != '.' && (n.substr(n.size() - 4) == ".jar" || n.substr(n.size() - 4) == ".JAR")) { Jar j; j.file = n; jars.push_back(j); }
  }
  closedir(d);
  std::sort(jars.begin(), jars.end(), [](const Jar& a, const Jar& b) { return a.file < b.file; });
  for (auto& j : jars) readJarInfo(j);
}

static void drawMenu(int sel, int top) {
  using namespace gfx;
  fill(0, 0, W, H, pal::BG);
  fill(0, 0, W, 36, pal::PANEL);
  text("Java-ігри", 10, 25, pal::AMBER, F16B);
  text(std::to_string(jars.size()), W - 10, 24, pal::DIM, F12, RIGHT);
  if (jars.empty()) {
    auto ls = wrap(sdReady() ? "Поклади .jar файли в папку /java на SD-картці" : "SD-картка не знайдена", W - 40, F12);
    int y = 140; for (auto& l : ls) { text(l, W / 2, y, pal::TXT, F12, CENTER); y += 18; }
  }
  const int RH = 52;
  for (int i = top, y = 44; i < (int)jars.size() && y + RH <= H - 24; i++, y += RH + 4) {
    Jar& j = jars[i];
    bool s = i == sel;
    fillRound(6, y, W - 12, RH, 8, s ? pal::LINE : pal::PANEL);
    if (s) strokeRect(6, y, W - 12, RH, pal::AMBER);
    int tx = 14;
    if (j.icon) {
      int sc = (j.iw <= 24 && j.ih <= 24) ? 2 : 1, iw = j.iw * sc, ih = j.ih * sc, ix = 12 + (40 - iw) / 2, iy = y + (RH - ih) / 2;
      for (int yy = 0; yy < ih; yy++) for (int xx = 0; xx < iw; xx++) fb[(iy + yy) * W + ix + xx] = j.icon[(yy / sc) * j.iw + xx / sc];
      tx = 58;
    }
    text(fit(j.name, W - tx - 14, F13B), tx, y + 22, s ? pal::AMBER : pal::TXT, F13B);
    text(fit(j.vendor.empty() ? j.file : j.vendor, W - tx - 14, F11), tx, y + 40, pal::SUB, F11);
  }
  uiHint("OK — грати");
  present();
}

static int menu() {
  int sel = 0, top = 0, visible = (gfx::H - 44 - 24) / 56;
  inputSetRepeat(REPEAT_MENU);
  drawMenu(sel, top);
  while (true) {
    int k = inputGet();
    if (k < 0) { delay(10); continue; }
    if (jars.empty()) continue;
    if (k == K_UP) sel = (sel + jars.size() - 1) % jars.size();
    else if (k == K_DOWN) sel = (sel + 1) % jars.size();
    else if (k == K_OK) { sfxSelect(); return sel; }
    else continue;
    sfxClick();
    if (sel < top) top = sel;
    if (sel >= top + visible) top = sel - visible + 1;
    drawMenu(sel, top);
  }
}

// ---------- VM task ----------
static void vmTask(void*) {
  int base; vm::cStackBase = &base;
  size_t freePs = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  size_t heap = freePs > 1700 * 1024 ? 640 * 1024 : 448 * 1024;   // the rest is for images and classes
  Serial.printf("PSRAM free %u KB, Java heap %u KB\n", (unsigned)(freePs / 1024), (unsigned)(heap / 1024));
  if (vm::boot("mem:", jarPath.c_str(), heap, "", "javax/microedition/midlet/MIDlet.boot(Ljava/lang/String;)V")) vm::runAll();
  Serial.println("VM finished");
  delay(300);
  esp_restart();
}

static void loading(const std::string& name) {
  using namespace gfx;
  fill(0, 0, W, H, pal::BG);
  text(fit(name, W - 20, F16B), W / 2, 150, pal::AMBER, F16B, CENTER);
  text("Завантаження…", W / 2, 176, pal::SUB, F12, CENTER);
  text("Назад: тап — ліва софт-клавіша,", W / 2, 260, pal::DIM, F11, CENTER);
  text("½ с — права, 2 с — вийти", W / 2, 276, pal::DIM, F11, CENTER);
  present();
}

void setup() {
  Serial.begin(115200);
  consoleBegin("java");
  for (int i = 0; i < 6; i++) pinMode(PINS[i], INPUT_PULLUP);
  if (!psramFound()) {
    gfx::fill(0, 0, gfx::W, gfx::H, pal::BG);
    gfx::text("PSRAM не знайдено", gfx::W / 2, 150, pal::RED, F13B, gfx::CENTER);
    gfx::text("Arduino: Tools → PSRAM → QSPI", gfx::W / 2, 175, pal::SUB, F11, gfx::CENTER);
    present();
    while (true) delay(1000);
  }
  scanJars();
  int sel = menu();
  Jar& j = jars[sel];
  jarPath = "/sd/java/" + j.file;
  std::string base = j.file.substr(0, j.file.size() - 4);
  mkdir("/sd/java/save", 0755);
  saveDir = "/sd/java/save/" + base;
  mkdir(saveDir.c_str(), 0755);
  for (auto& x : jars) free(x.icon);
  loading(j.name);
  for (int i = 0; i < 6; i++) held[i] = digitalRead(PINS[i]) == LOW;
  // the interpreter and the GC's stack scan want a big stack of their own
  xTaskCreatePinnedToCore(vmTask, "jvm", 40 * 1024, nullptr, 1, nullptr, 1);
}

void loop() { vTaskDelay(1000); }
