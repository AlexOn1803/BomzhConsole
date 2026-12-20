// Minimal PNG decoder (all colour types, bit depths 1-16, tRNS, Adam7) → RGB565 + optional 8-bit alpha.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "miniz.h"

static uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static inline uint16_t to565(int r, int g, int b) { return (uint16_t)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3)); }

// Palette images (depth <= 8) can be returned as 1 byte per pixel: *ix + *pal (RGB565) + *palA (alpha per entry or null).
bool pngDecode(const uint8_t* d, size_t n, int* W, int* H, uint16_t** px, uint8_t** alpha,
               uint8_t** ix = nullptr, uint16_t** pal565 = nullptr, uint8_t** palA = nullptr, int* npal = nullptr) {
  static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (n < 33 || memcmp(d, sig, 8)) return false;
  int w = 0, h = 0, depth = 0, ctype = 0, inter = 0;
  std::vector<uint8_t> idat, pal, trns;
  size_t p = 8;
  while (p + 8 <= n) {
    uint32_t len = be32(d + p); const uint8_t* ty = d + p + 4; const uint8_t* c = d + p + 8;
    if (p + 12 + len > n) break;
    if (!memcmp(ty, "IHDR", 4)) { w = be32(c); h = be32(c + 4); depth = c[8]; ctype = c[9]; inter = c[12]; }
    else if (!memcmp(ty, "PLTE", 4)) pal.assign(c, c + len);
    else if (!memcmp(ty, "tRNS", 4)) trns.assign(c, c + len);
    else if (!memcmp(ty, "IDAT", 4)) idat.insert(idat.end(), c, c + len);
    else if (!memcmp(ty, "IEND", 4)) break;
    p += 12 + len;
  }
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
  int ch = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
  if (!ch) return false;
  int bpp = (ch * depth + 7) / 8;                      // bytes per pixel for filtering
  size_t rawLen;
  uint8_t* raw = (uint8_t*)tinfl_decompress_mem_to_heap(idat.data(), idat.size(), &rawLen, TINFL_FLAG_PARSE_ZLIB_HEADER);
  if (!raw) return false;
  bool indexed = ix && ctype == 3 && depth <= 8;
  uint16_t* out = indexed ? nullptr : (uint16_t*)malloc((size_t)w * h * 2);
  uint8_t* al = indexed ? nullptr : (uint8_t*)malloc((size_t)w * h);
  uint8_t* io = indexed ? (uint8_t*)malloc((size_t)w * h) : nullptr;
  if ((!indexed && (!out || !al)) || (indexed && !io)) { free(out); free(al); free(io); mz_free(raw); return false; }
  bool anyAlpha = false;
  int maxv = (1 << depth) - 1;
  auto sample = [&](const uint8_t* row, int x, int k) -> int {   // channel k of pixel x scaled to 0..255
    if (depth == 8) return row[x * ch + k];
    if (depth == 16) return row[(x * ch + k) * 2];
    int bit = (x * ch + k) * depth;
    int v = (row[bit >> 3] >> (8 - depth - (bit & 7))) & maxv;
    return ctype == 3 ? v : v * 255 / maxv;
  };
  auto rawSample = [&](const uint8_t* row, int x, int k) -> int {   // unscaled (for tRNS key compare)
    if (depth == 16) return (row[(x * ch + k) * 2] << 8) | row[(x * ch + k) * 2 + 1];
    if (depth == 8) return row[x * ch + k];
    int bit = (x * ch + k) * depth;
    return (row[bit >> 3] >> (8 - depth - (bit & 7))) & maxv;
  };
  static const int ax0[7] = {0, 4, 0, 2, 0, 1, 0}, ay0[7] = {0, 0, 4, 0, 2, 0, 1}, adx[7] = {8, 8, 4, 4, 2, 2, 1}, ady[7] = {8, 8, 8, 4, 4, 2, 2};
  size_t pos = 0;
  int passes = inter ? 7 : 1;
  std::vector<uint8_t> prev, rowb;
  bool ok = true;
  for (int ps = 0; ps < passes && ok; ps++) {
    int x0 = inter ? ax0[ps] : 0, y0 = inter ? ay0[ps] : 0, dx = inter ? adx[ps] : 1, dy = inter ? ady[ps] : 1;
    int pw = (w - x0 + dx - 1) / dx, ph = (h - y0 + dy - 1) / dy;
    if (pw <= 0 || ph <= 0) continue;
    size_t stride = ((size_t)pw * ch * depth + 7) / 8;
    prev.assign(stride, 0); rowb.assign(stride, 0);
    for (int yy = 0; yy < ph; yy++) {
      if (pos + 1 + stride > rawLen) { ok = false; break; }
      uint8_t f = raw[pos++];
      memcpy(rowb.data(), raw + pos, stride); pos += stride;
      for (size_t i = 0; i < stride; i++) {
        int a = i >= (size_t)bpp ? rowb[i - bpp] : 0, b = prev[i], c = i >= (size_t)bpp ? prev[i - bpp] : 0;
        int v = rowb[i];
        switch (f) {
          case 1: v += a; break;
          case 2: v += b; break;
          case 3: v += (a + b) >> 1; break;
          case 4: { int pp = a + b - c, pa = abs(pp - a), pb = abs(pp - b), pc = abs(pp - c); v += (pa <= pb && pa <= pc) ? a : pb <= pc ? b : c; break; }
        }
        rowb[i] = (uint8_t)v;
      }
      int y = y0 + yy * dy;
      for (int xx = 0; xx < pw; xx++) {
        int x = x0 + xx * dx;
        int r, g, b, A = 255;
        if (indexed) { io[y * w + x] = (uint8_t)sample(rowb.data(), xx, 0); continue; }
        if (ctype == 3) {
          int i = sample(rowb.data(), xx, 0);
          if ((size_t)i * 3 + 2 < pal.size()) { r = pal[i * 3]; g = pal[i * 3 + 1]; b = pal[i * 3 + 2]; } else r = g = b = 0;
          if ((size_t)i < trns.size()) A = trns[i];
        } else if (ctype == 0 || ctype == 4) {
          r = g = b = sample(rowb.data(), xx, 0);
          if (ctype == 4) A = sample(rowb.data(), xx, 1);
          else if (trns.size() >= 2 && rawSample(rowb.data(), xx, 0) == ((trns[0] << 8) | trns[1])) A = 0;
        } else {
          r = sample(rowb.data(), xx, 0); g = sample(rowb.data(), xx, 1); b = sample(rowb.data(), xx, 2);
          if (ctype == 6) A = sample(rowb.data(), xx, 3);
          else if (trns.size() >= 6 && rawSample(rowb.data(), xx, 0) == ((trns[0] << 8) | trns[1]) &&
                   rawSample(rowb.data(), xx, 1) == ((trns[2] << 8) | trns[3]) && rawSample(rowb.data(), xx, 2) == ((trns[4] << 8) | trns[5])) A = 0;
        }
        out[y * w + x] = to565(r, g, b);
        al[y * w + x] = (uint8_t)A;
        if (A != 255) anyAlpha = true;
      }
      std::swap(prev, rowb);
    }
  }
  mz_free(raw);
  if (!ok) { free(out); free(al); free(io); return false; }
  if (indexed) {
    int np = (int)pal.size() / 3; if (np < 1) np = 1;
    uint16_t* p5 = (uint16_t*)calloc(256, 2); uint8_t* pa = (uint8_t*)malloc(256);
    bool anyA = false;
    for (int i = 0; i < 256; i++) {
      p5[i] = i < (int)pal.size() / 3 ? to565(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) : 0;
      pa[i] = i < (int)trns.size() ? trns[i] : 255;
      if (pa[i] != 255) anyA = true;
    }
    if (!anyA) { free(pa); pa = nullptr; }
    *W = w; *H = h; *ix = io; *pal565 = p5; *palA = pa; *npal = np; *px = nullptr; *alpha = nullptr;
    return true;
  }
  if (!anyAlpha) { free(al); al = nullptr; }
  *W = w; *H = h; *px = out; *alpha = al;
  return true;
}
