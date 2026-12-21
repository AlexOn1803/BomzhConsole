// Renders launcher screens of the S3 console on the PC (real launcher_ui code) into PPM files.
#include "BomzhCore.h"
#include "launcher_ui.h"
#include <dirent.h>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include "miniz.h"
bool pngDecode(const uint8_t* d, size_t n, int* W, int* H, uint16_t** px, uint8_t** alpha, uint8_t** ix, uint16_t** pal565, uint8_t** palA, int* npal);
using namespace gfx;
static int battPct = 76; static bool usbIn = false;
static void drawBattery(int x, int y, bool withText) {
  uint16_t c = usbIn ? pal::GREEN : battPct <= 10 ? pal::RED : battPct <= 25 ? pal::AMBER : pal::TXT;
  fill(x - 1, y - 1, 24 + (withText ? 34 : 0), 13, pal::BG);
  strokeRect(x, y, 20, 11, c); fill(x + 20, y + 3, 2, 5, c);
  int w = (16 * battPct + 50) / 100; if (w > 0) fill(x + 2, y + 2, w, 7, c);
  if (usbIn) { tri(x + 11, y - 1, x + 6, y + 6, x + 10, y + 6, pal::YELLOW); tri(x + 10, y + 5, x + 14, y + 5, x + 9, y + 12, pal::YELLOW); }
  if (withText) text(std::to_string(battPct) + "%", x + 26, y + 10, c, F11);
}
static void save(const char* fn) {
  FILE* f = fopen(fn, "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) { uint16_t c = fb[i]; uint8_t p[3] = {(uint8_t)((c >> 8) & 0xf8), (uint8_t)((c >> 3) & 0xfc), (uint8_t)(c << 3)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
static std::string readFile(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void jarIcon(const char* jar, GameEntry& g, const char* name, const char* vendor) {
  mz_zip_archive za; memset(&za, 0, sizeof za);
  g.java = true; g.title = name; g.desc = vendor;
  if (!mz_zip_reader_init_file(&za, jar, 0)) return;
  size_t n; uint8_t* png = (uint8_t*)mz_zip_reader_extract_file_to_heap(&za, "icon.png", &n, 0);
  if (png) {
    int w, h; uint16_t* px; uint8_t* al;
    if (pngDecode(png, n, &w, &h, &px, &al, nullptr, nullptr, nullptr, nullptr)) {
      for (int i = 0; i < w * h; i++) if (al && al[i] < 128) px[i] = rgb(0x0b0f14);
      g.icon565 = px; g.iw = w; g.ih = h;
    }
  }
  mz_zip_reader_end(&za);
}
static void loadPpm(const char* fn) {   // a 240x320 game frame into fb
  FILE* f = fopen(fn, "rb"); int w, h, m; if (!f) return; if (fscanf(f, "P6 %d %d %d", &w, &h, &m) != 3) return; fgetc(f);
  for (int i = 0; i < w * h && i < W * H; i++) { uint8_t p[3]; if (fread(p, 1, 3, f) != 3) break; fb[i] = rgb((p[0] << 16) | (p[1] << 8) | p[2]); }
  fclose(f);
}
int main() {
  LauncherState st;
  const char* G = "/home/claude/bomzhconsole/sd_card/games_s3/";
  std::vector<std::string> names;
  DIR* d = opendir(G); while (dirent* e = readdir(d)) { std::string n = e->d_name; if (n.size() > 4 && n.substr(n.size() - 4) == ".bin") names.push_back(n); } closedir(d);
  for (auto& n : names) {
    GameEntry g; g.file = n; g.title = titleFor(n, &g.desc); g.size = 530000;
    std::string t = readFile(std::string(G) + n.substr(0, n.size() - 4) + ".txt"); if (!t.empty()) parseGameTxt(t, g);
    g.installed = n == "candy.bin";
    st.games.push_back(g);
  }
  std::sort(st.games.begin(), st.games.end(), [](const GameEntry& a, const GameEntry& b) { return a.installed != b.installed ? a.installed : a.title < b.title; });
  GameEntry j1, j2;
  jarIcon("/home/claude/bzjvm/jars/diamondrush.jar", j1, "Diamond Rush", "Gameloft");
  jarIcon("/home/claude/bzjvm/jars/spaceminer.jar", j2, "Space Miner", "Qplaze");
  st.games.push_back(j1); st.games.push_back(j2);
  st.sd = true; st.sdTotal = 16000000000ull; st.sdUsed = 1200000000ull; st.sound = true; st.volume = 2; st.vibro = true;
  buildItems(st);
  st.sel = 1; drawMenu(st); drawBattery(W - 62, 13, true); save("menu1.ppm");
  for (int i = 0; i < (int)st.items.size(); i++) if (st.items[i].kind == IT_GAME && st.games[st.items[i].game].java) { st.sel = i; break; }
  drawMenu(st); drawBattery(W - 62, 13, true); save("menu2.ppm");
  st.sel = (int)st.items.size() - 1; usbIn = true; battPct = 54; st.msg = "Вібрація увімкнена";
  drawMenu(st); drawBattery(W - 62, 13, true); save("menu3.ppm");
  usbIn = false; battPct = 76; st.msg = "";
  drawWifi("BomzhConsole", "bomzh2026", "http://192.168.4.1", "Отримано Space Miner.jar (370 КБ)", 1); save("wifi.ppm");
  drawInstall("Цукерки", 330 * 1024, 527 * 1024); save("install.ppm");
  // Java loading screen
  fill(0, 0, W, H, pal::BG);
  text("Space Miner", W / 2, 150, pal::AMBER, F16B, CENTER);
  text("Завантаження…", W / 2, 176, pal::SUB, F12, CENTER);
  text("A — «5», Start — ліва софт-клавіша, B — права", W / 2, 236, pal::DIM, F11, CENTER);
  text("X «*»   Y «#»   Select «0»", W / 2, 252, pal::DIM, F11, CENTER);
  text("L1 «1»   R1 «3»   L2 «7»   R2 «9»", W / 2, 268, pal::DIM, F11, CENTER);
  text("Menu — вийти з гри", W / 2, 284, pal::DIM, F11, CENTER);
  save("loading.ppm");
  // charging toast over a game frame
  loadPpm("/home/claude/bzjvm/out/sm4/shot_013000.ppm");
  usbIn = true; battPct = 41;
  fillRound(W / 2 - 70, 8, 140, 26, 8, pal::PANEL); strokeRect(W / 2 - 70, 8, 140, 26, pal::GREEN);
  drawBattery(W / 2 - 60, 16, false);
  text("Заряджається 41%", W / 2 - 32, 26, pal::TXT, F11);
  save("toast.ppm");
  // exit dialog over Diamond Rush
  loadPpm("/home/claude/bzjvm/out/dr2/shot_017500.ppm");
  { std::string o[2] = {"Вийти", "Грати далі"}; uiDialog("МЕНЮ", "Вийти до списку ігор?\nЗбережеться лише те, що гра зберегла сама.", o, 2, 1); }
  save("exit.ppm");
  return 0;
}
