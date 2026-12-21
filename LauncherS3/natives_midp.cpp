// MIDP natives: images, drawing, fonts, record stores, events and the screen.
#include "vm.h"
#include "host.h"
#include "bz_fonts.h"
#include "bz_synth.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <deque>

using namespace vm;
bool pngDecode(const uint8_t* d, size_t n, int* W, int* H, uint16_t** px, uint8_t** alpha, uint8_t** ix, uint16_t** pal565, uint8_t** palA, int* npal);
#define NAT(name) static NRes name(JThread* t, slot_t* a, slot_t* r)
#define RET_OBJ(o) do { r[0] = (slot_t)(o); return N_OK; } while (0)

// ---------- images ----------
// px/al: RGB565 (+ alpha) image; ix/pal/palA: palette image, 1 byte per pixel (immutable PNGs)
struct Img { int w, h; uint16_t* px; uint8_t* al; uint8_t* ix = nullptr; uint16_t* pal = nullptr; uint8_t* palA = nullptr;
  size_t bytes() const { return ix ? (size_t)w * h + 768 : (size_t)w * h * (al ? 3 : 2); }
  bool hasAlpha() const { return ix ? palA != nullptr : al != nullptr; }
  inline uint16_t c(int i) const { return ix ? pal[ix[i]] : px[i]; }
  inline int a(int i) const { return ix ? (palA ? palA[ix[i]] : 255) : (al ? al[i] : 255); } };
static std::vector<Img*> imgs(1, nullptr);
static std::vector<int> freeIds;
static int imgIdSlot = -1;
size_t imageBytes;

static int addImg(Img* im) {
  imageBytes += im->bytes();
  if (!freeIds.empty()) { int id = freeIds.back(); freeIds.pop_back(); imgs[id] = im; return id; }
  imgs.push_back(im); return (int)imgs.size() - 1;
}
static int newImg(int w, int h, uint16_t* px, uint8_t* al) { Img* im = new Img(); im->w = w; im->h = h; im->px = px; im->al = al; return addImg(im); }
static void freeImg(int id) {
  if (id <= 0 || id >= (int)imgs.size() || !imgs[id]) return;
  Img* im = imgs[id];
  imageBytes -= im->bytes();
  free(im->px); free(im->al); free(im->ix); free(im->pal); free(im->palA); delete im; imgs[id] = nullptr; freeIds.push_back(id);
}
static void onImageGc(Obj* o) {
  if (imgIdSlot < 0) imgIdSlot = instFieldSlot(o->cls, "id");
  freeImg(I(fields(o)[imgIdSlot]));
}
static inline Img* IMG(slot_t s) { int id = I(s); return (id > 0 && id < (int)imgs.size()) ? imgs[id] : nullptr; }
static inline uint16_t c565(uint32_t c) { return (uint16_t)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x1f)); }
static inline uint32_t c888(uint16_t c) {
  uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
}
static inline uint16_t blend(uint16_t d, uint16_t s, int a) {   // a: 0..255 of s
  uint32_t rb = d & 0xf81f, g = d & 0x07e0, srb = s & 0xf81f, sg = s & 0x07e0;
  a = (a + 4) >> 3;   // 0..32
  rb = (rb + (((srb - rb) * a) >> 5)) & 0xf81f;
  g = (g + (((sg - g) * a) >> 5)) & 0x07e0;
  return (uint16_t)(rb | g);
}

struct Clip { int x0, y0, x1, y1; };
static inline Clip mkClip(Img* d, int cx, int cy, int cw, int ch) {
  Clip c{cx, cy, cx + cw, cy + ch};
  if (c.x0 < 0) c.x0 = 0; if (c.y0 < 0) c.y0 = 0;
  if (c.x1 > d->w) c.x1 = d->w; if (c.y1 > d->h) c.y1 = d->h;
  return c;
}
static inline void plot(Img* d, const Clip& c, int x, int y, uint16_t col) {
  if (x >= c.x0 && x < c.x1 && y >= c.y0 && y < c.y1) d->px[y * d->w + x] = col;
}
static void hspan(Img* d, const Clip& c, int x0, int x1, int y, uint16_t col) {   // inclusive
  if (y < c.y0 || y >= c.y1) return;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (x0 < c.x0) x0 = c.x0; if (x1 >= c.x1) x1 = c.x1 - 1;
  uint16_t* p = d->px + y * d->w;
  for (int x = x0; x <= x1; x++) p[x] = col;
}

NAT(im_create) {
  int w = I(a[0]), h = I(a[1]);
  uint16_t* px = (uint16_t*)malloc((size_t)w * h * 2);
  if (!px) { gc(); px = (uint16_t*)malloc((size_t)w * h * 2); }
  if (!px) { throwNew(t, "java/lang/OutOfMemoryError", "image"); return N_EXC; }
  for (int i = 0; i < w * h; i++) px[i] = 0xffff;
  r[0] = newImg(w, h, px, nullptr); return N_OK;
}
NAT(im_decode) {
  Obj* b = R(a[0]); int off = I(a[1]), len = I(a[2]);
  if (!b) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  if (off < 0 || len < 0 || off + len > alen(b)) { throwNew(t, "java/lang/ArrayIndexOutOfBoundsException"); return N_EXC; }
  int w, h, np; uint16_t* px; uint8_t* al; uint8_t* ix = nullptr; uint16_t* pal; uint8_t* pa;
  bool ok = pngDecode(adata<uint8_t>(b) + off, len, &w, &h, &px, &al, &ix, &pal, &pa, &np);
  if (!ok) { gc(); ok = pngDecode(adata<uint8_t>(b) + off, len, &w, &h, &px, &al, &ix, &pal, &pa, &np); }
  if (!ok) { r[0] = 0; return N_OK; }
  if (ix) { Img* im = new Img(); im->w = w; im->h = h; im->px = nullptr; im->al = nullptr; im->ix = ix; im->pal = pal; im->palA = pa; r[0] = addImg(im); return N_OK; }
  r[0] = newImg(w, h, px, al); return N_OK;
}
NAT(im_rgb) {
  Obj* arr = R(a[0]); int w = I(a[1]), h = I(a[2]); bool alpha = I(a[3]);
  if (!arr) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  if (w <= 0 || h <= 0 || alen(arr) < w * h) { throwNew(t, "java/lang/IllegalArgumentException"); return N_EXC; }
  uint16_t* px = (uint16_t*)malloc((size_t)w * h * 2); uint8_t* al = alpha ? (uint8_t*)malloc((size_t)w * h) : nullptr;
  const uint32_t* s = adata<uint32_t>(arr);
  bool any = false;
  for (int i = 0; i < w * h; i++) { px[i] = c565(s[i]); if (al) { al[i] = s[i] >> 24; if (al[i] != 255) any = true; } }
  if (al && !any) { free(al); al = nullptr; }
  r[0] = newImg(w, h, px, al); return N_OK;
}
// maps a destination pixel (u,v) inside the transformed region back to the source region
static inline void invT(int tr, int u, int v, int w, int h, int* x, int* y) {
  switch (tr) {
    default: *x = u; *y = v; break;
    case 1: *x = u; *y = h - 1 - v; break;              // MIRROR_ROT180
    case 2: *x = w - 1 - u; *y = v; break;              // MIRROR
    case 3: *x = w - 1 - u; *y = h - 1 - v; break;      // ROT180
    case 4: *x = v; *y = u; break;                      // MIRROR_ROT270
    case 5: *x = v; *y = h - 1 - u; break;              // ROT90
    case 6: *x = w - 1 - v; *y = u; break;              // ROT270
    case 7: *x = w - 1 - v; *y = h - 1 - u; break;      // MIRROR_ROT90
  }
}
NAT(im_copy) {
  Img* s = IMG(a[0]); int sx = I(a[1]), sy = I(a[2]), w = I(a[3]), h = I(a[4]), tr = I(a[5]);
  if (!s || sx < 0 || sy < 0 || w <= 0 || h <= 0 || sx + w > s->w || sy + h > s->h) { throwNew(t, "java/lang/IllegalArgumentException"); return N_EXC; }
  int dw = (tr & 4) ? h : w, dh = (tr & 4) ? w : h;
  if (s->ix) {
    Img* im = new Img(); im->w = dw; im->h = dh; im->px = nullptr; im->al = nullptr;
    im->ix = (uint8_t*)malloc((size_t)dw * dh); im->pal = (uint16_t*)malloc(512); memcpy(im->pal, s->pal, 512);
    if (s->palA) { im->palA = (uint8_t*)malloc(256); memcpy(im->palA, s->palA, 256); }
    for (int v = 0; v < dh; v++) for (int u = 0; u < dw; u++) { int x, y; invT(tr, u, v, w, h, &x, &y); im->ix[v * dw + u] = s->ix[(sy + y) * s->w + sx + x]; }
    r[0] = addImg(im); return N_OK;
  }
  uint16_t* px = (uint16_t*)malloc((size_t)dw * dh * 2); uint8_t* al = s->al ? (uint8_t*)malloc((size_t)dw * dh) : nullptr;
  for (int v = 0; v < dh; v++) for (int u = 0; u < dw; u++) {
    int x, y; invT(tr, u, v, w, h, &x, &y);
    int si = (sy + y) * s->w + sx + x;
    px[v * dw + u] = s->px[si]; if (al) al[v * dw + u] = s->al[si];
  }
  r[0] = newImg(dw, dh, px, al); return N_OK;
}
NAT(im_w) { Img* i = IMG(a[0]); r[0] = i ? i->w : 0; return N_OK; }
NAT(im_h) { Img* i = IMG(a[0]); r[0] = i ? i->h : 0; return N_OK; }
NAT(im_free) { freeImg(I(a[0])); return N_OK; }
NAT(im_getRGB) {
  Img* s = IMG(a[0]); Obj* out = R(a[1]); int off = I(a[2]), scan = I(a[3]), x = I(a[4]), y = I(a[5]), w = I(a[6]), h = I(a[7]);
  if (!out) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  if (x < 0 || y < 0 || x + w > s->w || y + h > s->h) { throwNew(t, "java/lang/IllegalArgumentException"); return N_EXC; }
  uint32_t* o = adata<uint32_t>(out); int n = alen(out);
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    int k = off + j * scan + i;
    if (k < 0 || k >= n) { throwNew(t, "java/lang/ArrayIndexOutOfBoundsException"); return N_EXC; }
    int si = (y + j) * s->w + x + i;
    o[k] = ((uint32_t)s->a(si) << 24) | c888(s->c(si));
  }
  return N_OK;
}

// ---------- drawing ----------
NAT(g_fillRect) {
  Img* d = IMG(a[0]); if (!d || !d->px) return N_OK;
  Clip c = mkClip(d, I(a[5]), I(a[6]), I(a[7]), I(a[8]));
  int x0 = I(a[1]), y0 = I(a[2]), x1 = x0 + I(a[3]), y1 = y0 + I(a[4]);
  if (x0 < c.x0) x0 = c.x0; if (y0 < c.y0) y0 = c.y0; if (x1 > c.x1) x1 = c.x1; if (y1 > c.y1) y1 = c.y1;
  uint16_t col = c565(I(a[9]));
  for (int y = y0; y < y1; y++) { uint16_t* p = d->px + y * d->w; for (int x = x0; x < x1; x++) p[x] = col; }
  return N_OK;
}
NAT(g_line) {
  Img* d = IMG(a[0]); if (!d || !d->px) return N_OK;
  Clip c = mkClip(d, I(a[5]), I(a[6]), I(a[7]), I(a[8]));
  int x0 = I(a[1]), y0 = I(a[2]), x1 = I(a[3]), y1 = I(a[4]); uint16_t col = c565(I(a[9]));
  if (y0 == y1) { hspan(d, c, x0, x1, y0, col); return N_OK; }
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  for (int n = 0; n < 10000; n++) {
    plot(d, c, x0, y0, col);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
  return N_OK;
}
static void fillTri(Img* d, const Clip& c, int x1, int y1, int x2, int y2, int x3, int y3, uint16_t col) {
  if (y1 > y2) { std::swap(x1, x2); std::swap(y1, y2); }
  if (y1 > y3) { std::swap(x1, x3); std::swap(y1, y3); }
  if (y2 > y3) { std::swap(x2, x3); std::swap(y2, y3); }
  if (y1 == y3) { hspan(d, c, std::min(x1, std::min(x2, x3)), std::max(x1, std::max(x2, x3)), y1, col); return; }
  for (int y = std::max(y1, c.y0); y <= std::min(y3, c.y1 - 1); y++) {
    int xa = x1 + (int)((int64_t)(x3 - x1) * (y - y1) / (y3 - y1));
    int xb = y < y2 ? (y2 == y1 ? x2 : x1 + (int)((int64_t)(x2 - x1) * (y - y1) / (y2 - y1)))
                    : (y3 == y2 ? x2 : x2 + (int)((int64_t)(x3 - x2) * (y - y2) / (y3 - y2)));
    hspan(d, c, xa, xb, y, col);
  }
}
NAT(g_tri) {
  Img* d = IMG(a[0]); if (!d || !d->px) return N_OK;
  Clip c = mkClip(d, I(a[7]), I(a[8]), I(a[9]), I(a[10]));
  fillTri(d, c, I(a[1]), I(a[2]), I(a[3]), I(a[4]), I(a[5]), I(a[6]), c565(I(a[11])));
  return N_OK;
}
static bool angIn(double ang, int sa, int aa) {   // degrees, counter-clockwise from 3 o'clock
  if (aa >= 360 || aa <= -360) return true;
  if (aa < 0) { sa += aa; aa = -aa; }
  double s = fmod(sa, 360.0); if (s < 0) s += 360;
  double d = ang - s; while (d < 0) d += 360; while (d >= 360) d -= 360;
  return d <= aa;
}
NAT(g_arc) {
  Img* d = IMG(a[0]); if (!d || !d->px) return N_OK;
  int x = I(a[1]), y = I(a[2]), w = I(a[3]), h = I(a[4]), sa = I(a[5]), aa = I(a[6]); bool fill = I(a[7]);
  Clip c = mkClip(d, I(a[8]), I(a[9]), I(a[10]), I(a[11])); uint16_t col = c565(I(a[12]));
  if (w < 0 || h < 0 || aa == 0) return N_OK;
  double rx = w / 2.0, ry = h / 2.0, cx = x + rx, cy = y + ry;
  if (fill) {
    for (int py = y; py <= y + h; py++) for (int px = x; px <= x + w; px++) {
      double dx = (px + 0.5 - cx) / (rx + 0.5), dy = (py + 0.5 - cy) / (ry + 0.5);
      if (dx * dx + dy * dy > 1.0) continue;
      double ang = atan2(-(py + 0.5 - cy), px + 0.5 - cx) * 180 / M_PI; if (ang < 0) ang += 360;
      if (angIn(ang, sa, aa)) plot(d, c, px, py, col);
    }
  } else {
    int steps = (int)((rx + ry) * 4) + 8;
    for (int i = 0; i <= steps; i++) {
      double ang = 360.0 * i / steps;
      if (!angIn(ang, sa, aa)) continue;
      double rad = ang * M_PI / 180;
      plot(d, c, (int)lround(cx + cos(rad) * rx - 0.5 + 0.5 * (cos(rad) > 0 ? 0 : 0)), (int)lround(cy - sin(rad) * ry), col);
    }
  }
  return N_OK;
}
NAT(g_image) {
  Img* d = IMG(a[0]); Img* s = IMG(a[1]); if (!d || !s || !d->px) return N_OK;
  int sx = I(a[2]), sy = I(a[3]), w = I(a[4]), h = I(a[5]), tr = I(a[6]), dx = I(a[7]), dy = I(a[8]);
  Clip c = mkClip(d, I(a[9]), I(a[10]), I(a[11]), I(a[12]));
  if (sx < 0) { w += sx; sx = 0; } if (sy < 0) { h += sy; sy = 0; }
  if (sx + w > s->w) w = s->w - sx; if (sy + h > s->h) h = s->h - sy;
  if (w <= 0 || h <= 0) return N_OK;
  int dw = (tr & 4) ? h : w, dh = (tr & 4) ? w : h;
  int u0 = std::max(0, c.x0 - dx), u1 = std::min(dw, c.x1 - dx), v0 = std::max(0, c.y0 - dy), v1 = std::min(dh, c.y1 - dy);
  if (u0 >= u1 || v0 >= v1) return N_OK;
  if (s->ix) {
    for (int v = v0; v < v1; v++) {
      uint16_t* dp = d->px + (dy + v) * d->w + dx;
      if (tr == 0) {
        const uint8_t* sp = s->ix + (sy + v) * s->w + sx;
        if (!s->palA) for (int u = u0; u < u1; u++) dp[u] = s->pal[sp[u]];
        else for (int u = u0; u < u1; u++) { int A = s->palA[sp[u]]; if (A == 255) dp[u] = s->pal[sp[u]]; else if (A) dp[u] = blend(dp[u], s->pal[sp[u]], A); }
        continue;
      }
      for (int u = u0; u < u1; u++) {
        int x, y; invT(tr, u, v, w, h, &x, &y);
        int k = s->ix[(sy + y) * s->w + sx + x]; int A = s->palA ? s->palA[k] : 255;
        if (A == 255) dp[u] = s->pal[k]; else if (A) dp[u] = blend(dp[u], s->pal[k], A);
      }
    }
    return N_OK;
  }
  if (tr == 0 && !s->al) {
    for (int v = v0; v < v1; v++) memcpy(d->px + (dy + v) * d->w + dx + u0, s->px + (sy + v) * s->w + sx + u0, (u1 - u0) * 2);
    return N_OK;
  }
  for (int v = v0; v < v1; v++) {
    uint16_t* dp = d->px + (dy + v) * d->w + dx;
    for (int u = u0; u < u1; u++) {
      int x, y; invT(tr, u, v, w, h, &x, &y);
      int si = (sy + y) * s->w + sx + x;
      if (s->al) { int A = s->al[si]; if (A == 0) continue; dp[u] = A == 255 ? s->px[si] : blend(dp[u], s->px[si], A); }
      else dp[u] = s->px[si];
    }
  }
  return N_OK;
}
NAT(g_rgb) {
  Img* d = IMG(a[0]); Obj* arr = R(a[1]); if (!d || !d->px) return N_OK;
  if (!arr) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; }
  int off = I(a[2]), scan = I(a[3]), x = I(a[4]), y = I(a[5]), w = I(a[6]), h = I(a[7]); bool alpha = I(a[8]);
  Clip c = mkClip(d, I(a[9]), I(a[10]), I(a[11]), I(a[12]));
  const uint32_t* s = adata<uint32_t>(arr); int n = alen(arr);
  for (int j = 0; j < h; j++) {
    int py = y + j; if (py < c.y0 || py >= c.y1) continue;
    for (int i = 0; i < w; i++) {
      int px = x + i; if (px < c.x0 || px >= c.x1) continue;
      int k = off + j * scan + i; if (k < 0 || k >= n) continue;
      uint32_t v = s[k]; int A = alpha ? v >> 24 : 255;
      if (A == 0) continue;
      uint16_t* p = d->px + py * d->w + px;
      *p = A == 255 ? c565(v) : blend(*p, c565(v), A);
    }
  }
  return N_OK;
}

// ---------- fonts ----------
static const Font* fontById(int id) {
  static const Font* F[6] = {&F11, &F11B, &F12, &F12B, &F13B, &F16B};
  return F[id < 0 || id > 5 ? 2 : id];
}
static const Glyph* glyph(const Font& f, uint32_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) { int m = (lo + hi) / 2; if (f.g[m].cp == cp) return &f.g[m]; if (f.g[m].cp < cp) lo = m + 1; else hi = m - 1; }
  if (cp != '?') return glyph(f, '?');
  return &f.g[0];
}
static std::vector<uint32_t> cps(Obj* s) {
  std::string u = toUtf8(s); std::vector<uint32_t> o;
  for (size_t i = 0; i < u.size();) {
    uint8_t c = u[i]; uint32_t cp; int k;
    if (c < 0x80) { cp = c; k = 1; } else if ((c & 0xe0) == 0xc0) { cp = c & 0x1f; k = 2; } else if ((c & 0xf0) == 0xe0) { cp = c & 0x0f; k = 3; } else { cp = c & 7; k = 4; }
    for (int j = 1; j < k && i + j < u.size(); j++) cp = (cp << 6) | (u[i + j] & 0x3f);
    i += k; o.push_back(cp);
  }
  return o;
}
static int textWidth(const Font& f, const std::vector<uint32_t>& s) { int w = 0; for (uint32_t c : s) w += glyph(f, c)->adv16; return (w + 15) / 16; }
NAT(f_height) { r[0] = fontById(I(a[0]))->lineH; return N_OK; }
NAT(f_base) { r[0] = fontById(I(a[0]))->ascent + 1; return N_OK; }
NAT(f_width) { if (!a[1]) { throwNew(t, "java/lang/NullPointerException"); return N_EXC; } r[0] = textWidth(*fontById(I(a[0])), cps(R(a[1]))); return N_OK; }
NAT(g_string) {
  Img* d = IMG(a[0]); if (!d || !d->px) return N_OK;
  const Font& f = *fontById(I(a[4]));
  std::vector<uint32_t> s = cps(R(a[1]));
  int x = I(a[2]), top = I(a[3]);
  Clip c = mkClip(d, I(a[5]), I(a[6]), I(a[7]), I(a[8])); uint16_t col = c565(I(a[9]));
  int base = top + f.ascent + 1, pen16 = x * 16;
  for (uint32_t cp : s) {
    const Glyph* g = glyph(f, cp);
    int gx = (pen16 + 8) / 16 + g->x, gy = base + g->y;
    const uint8_t* b = f.bmp + g->off;
    for (int k = 0, n = g->w * g->h; k < n; k++) {
      uint8_t v = (k & 1) ? (b[k >> 1] & 15) : (b[k >> 1] >> 4);
      if (!v) continue;
      int px = gx + k % g->w, py = gy + k / g->w;
      if (px < c.x0 || px >= c.x1 || py < c.y0 || py >= c.y1) continue;
      uint16_t* p = d->px + py * d->w + px;
      *p = v == 15 ? col : blend(*p, col, v * 17);
    }
    pen16 += g->adv16;
  }
  return N_OK;
}

// ---------- record stores ----------
static std::string rmsName(Obj* s) { return "rms_" + toUtf8(s); }
NAT(rs_load) {
  std::vector<uint8_t> d;
  if (!host_load(rmsName(R(a[0])).c_str(), d)) RET_OBJ(nullptr);
  Obj* b = newArray('B', (int)d.size());
  if (!b) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  memcpy(adata<uint8_t>(b), d.data(), d.size()); RET_OBJ(b);
}
NAT(rs_save) { Obj* b = R(a[1]); r[0] = host_save(rmsName(R(a[0])).c_str(), adata<uint8_t>(b), alen(b)); return N_OK; }
NAT(rs_delete) { r[0] = host_remove(rmsName(R(a[0])).c_str()); return N_OK; }
NAT(rs_list) {
  std::vector<std::string> all, names; host_list(all);
  for (auto& n : all) if (n.rfind("rms_", 0) == 0) names.push_back(n.substr(4));
  Obj* arr = newArray(arrayClassOf(cString), (int)names.size());
  if (!arr) { throwNew(t, "java/lang/OutOfMemoryError"); return N_EXC; }
  for (size_t i = 0; i < names.size(); i++) adata<Obj*>(arr)[i] = newString(names[i].c_str());
  RET_OBJ(arr);
}

// ---------- console bridge ----------
namespace vm {
JThread* eventWaiter;
static std::deque<int> evq;
static void pump() { int e; while ((e = host_poll_event()) != 0) evq.push_back(e); }
bool eventPending() { pump(); return !evq.empty(); }
}
NAT(n_wait) {
  pump();
  if (!evq.empty()) { r[0] = evq.front(); evq.pop_front(); t->retryPhase = 0; eventWaiter = nullptr; return N_OK; }
  int ms = I(a[0]);
  if (t->retryPhase == 1 || ms <= 0) { t->retryPhase = 0; eventWaiter = nullptr; r[0] = 0; if (ms <= 0) t->yieldNow = true; return N_OK; }
  t->state = T_SLEEP; t->wakeAt = host_millis() + ms; t->retryPhase = 1; eventWaiter = t;
  return N_RETRY;
}
NAT(n_flush) { Img* i = IMG(a[0]); if (i && i->px) host_present(i->px, i->w, i->h); return N_OK; }
NAT(n_exit) { exiting = true; host_exit(); t->state = T_DEAD; return N_RETRY; }
static std::vector<std::pair<std::string, std::string>> manifest;
static void loadManifest() {
  static bool done; if (done) return; done = true;
  std::vector<uint8_t> d;
  if (!readResource("META-INF/MANIFEST.MF", d)) return;
  std::string s(d.begin(), d.end()), line;
  std::vector<std::string> lines;
  size_t p = 0;
  while (p <= s.size()) {
    size_t e = s.find('\n', p); if (e == std::string::npos) e = s.size();
    std::string l = s.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back();
    if (!l.empty() && l[0] == ' ' && !lines.empty()) lines.back() += l.substr(1); else lines.push_back(l);
    p = e + 1;
  }
  for (auto& l : lines) { size_t c = l.find(':'); if (c == std::string::npos) continue; std::string v = l.substr(c + 1); while (!v.empty() && v[0] == ' ') v.erase(0, 1); manifest.push_back({l.substr(0, c), v}); }
}
NAT(n_prop) {
  loadManifest();
  std::string k = toUtf8(R(a[0]));
  for (auto& e : manifest) if (e.first == k) RET_OBJ(newString(e.second.c_str()));
  RET_OBJ(nullptr);
}
NAT(n_vibrate) { host_vibrate(I(a[0])); return N_OK; }
NAT(n_tone) { host_tone(I(a[0]), I(a[1])); return N_OK; }
NAT(n_midiLoad) {
  Obj* b = R(a[0]); if (!b) { r[0] = 0; return N_OK; }
  r[0] = synth::midiLoad(adata<uint8_t>(b), alen(b)); return N_OK;
}
NAT(n_midiFree) { synth::midiFree(I(a[0])); return N_OK; }
NAT(n_midiPlay) { synth::midiPlay(I(a[0]), I(a[1])); host_audio_wake(); return N_OK; }
NAT(n_midiStop) { synth::midiStop(I(a[0])); return N_OK; }
NAT(n_midiPlaying) { r[0] = synth::midiPlaying(I(a[0])); return N_OK; }
NAT(n_midiVolume) { synth::midiSetVolume(I(a[0]), I(a[1])); return N_OK; }
NAT(n_midiDuration) { r[0] = synth::midiDurationMs(I(a[0])); return N_OK; }
NAT(n_midiPosition) { r[0] = synth::midiPositionMs(I(a[0])); return N_OK; }

namespace vm { extern void (*onFree)(Obj*); }
void registerMidpNatives() {
  onFree = onImageGc;
  struct { const char* k; NativeFn f; } T[] = {
    {"javax/microedition/lcdui/Image.create0(II)I", im_create},
    {"javax/microedition/lcdui/Image.decode0([BII)I", im_decode},
    {"javax/microedition/lcdui/Image.rgb0([IIIZ)I", im_rgb},
    {"javax/microedition/lcdui/Image.copy0(IIIIII)I", im_copy},
    {"javax/microedition/lcdui/Image.width0(I)I", im_w},
    {"javax/microedition/lcdui/Image.height0(I)I", im_h},
    {"javax/microedition/lcdui/Image.free0(I)V", im_free},
    {"javax/microedition/lcdui/Image.getRGB0(I[IIIIIII)V", im_getRGB},
    {"javax/microedition/lcdui/Graphics.fillRect0(IIIIIIIIII)V", g_fillRect},
    {"javax/microedition/lcdui/Graphics.drawLine0(IIIIIIIIII)V", g_line},
    {"javax/microedition/lcdui/Graphics.fillTri0(IIIIIIIIIIII)V", g_tri},
    {"javax/microedition/lcdui/Graphics.arc0(IIIIIIIZIIIII)V", g_arc},
    {"javax/microedition/lcdui/Graphics.drawImage0(IIIIIIIIIIIII)V", g_image},
    {"javax/microedition/lcdui/Graphics.drawString0(ILjava/lang/String;IIIIIIII)V", g_string},
    {"javax/microedition/lcdui/Graphics.drawRGB0(I[IIIIIIIZIIII)V", g_rgb},
    {"javax/microedition/lcdui/Font.height0(I)I", f_height},
    {"javax/microedition/lcdui/Font.baseline0(I)I", f_base},
    {"javax/microedition/lcdui/Font.width0(ILjava/lang/String;)I", f_width},
    {"javax/microedition/rms/RecordStore.load0(Ljava/lang/String;)[B", rs_load},
    {"javax/microedition/rms/RecordStore.save0(Ljava/lang/String;[B)Z", rs_save},
    {"javax/microedition/rms/RecordStore.delete0(Ljava/lang/String;)Z", rs_delete},
    {"javax/microedition/rms/RecordStore.list0()[Ljava/lang/String;", rs_list},
    {"bz/Native.waitEvent(I)I", n_wait},
    {"bz/Native.flush(I)V", n_flush},
    {"bz/Native.exit()V", n_exit},
    {"bz/Native.appProperty(Ljava/lang/String;)Ljava/lang/String;", n_prop},
    {"bz/Native.vibrate(I)V", n_vibrate},
    {"bz/Native.tone(II)V", n_tone},
    {"bz/Native.midiLoad([B)I", n_midiLoad},
    {"bz/Native.midiFree(I)V", n_midiFree},
    {"bz/Native.midiPlay(II)V", n_midiPlay},
    {"bz/Native.midiStop(I)V", n_midiStop},
    {"bz/Native.midiPlaying(I)Z", n_midiPlaying},
    {"bz/Native.midiVolume(II)V", n_midiVolume},
    {"bz/Native.midiDuration(I)I", n_midiDuration},
    {"bz/Native.midiPosition(I)I", n_midiPosition},
  };
  for (auto& e : T) registerNative(e.k, e.f);
}
