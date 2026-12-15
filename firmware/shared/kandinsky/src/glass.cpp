#include <kandinsky/glass.h>
#include <math.h>

#include <algorithm>

/* Cooki glass: what a pixel of glass costs is what apps take to draw */
#pragma GCC optimize("O2")

#if !PLATFORM_DEVICE
namespace Ion::Display { extern unsigned long g_simCount[8]; }
#endif
namespace KDGlass {

/* Values are in 1/256 of a gray level: 0 is black, 15 * 256 white. */
constexpr int L = 256;

// A sine of period 1024, between -256 and 256 (two parabolas)
static int isin(int phase) {
  phase &= 1023;
  int q = phase & 511;
  int v = q * (512 - q) >> 8;
  return phase < 512 ? v : -v;
}

static constexpr int clampi(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// A hash of a cell of the screen, for the stars
static uint32_t hash(uint32_t x, uint32_t y) {
  uint32_t h = x * 374761393u + y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

/* Givre: a pale winter sky crossed by discs of ice. Sharp, each disc has a
 * crisp edge, lit on its upper left and shaded on its lower right; through the
 * glass, they melt into soft domes. */
struct Disc {
  int16_t x, y, r, amp;
};
constexpr Disc k_discs[] = {{246, 64, 96, -3 * L},
                            {52, 196, 74, -2 * L},
                            {176, 236, 124, -L * 3 / 2},
                            {104, 26, 44, -L * 3 / 2},
                            {300, 196, 34, -2 * L}};
static constexpr int frost(int x, int y, bool soft) {
  int v = 14 * L + L / 2 - (x + y) * (3 * L) / 560;
  for (const Disc& d : k_discs) {
    int dx = x - d.x, dy = y - d.y;
    int d2 = dx * dx + dy * dy;
    if (soft) {
      int r = d.r + 24;
      int r2 = r * r;
      if (d2 < r2) {
        int f = (r2 - d2) * 256 / r2;
        v += d.amp * f / 256 * f / 256 * 3 / 4;
      }
      continue;
    }
    int r2 = d.r * d.r;
    if (d2 >= r2) {
      continue;
    }
    int f = (r2 - d2) * 256 / r2;
    v += d.amp * (128 + f / 2) / 256;
    // The rim, two pixels wide: light where it faces the light, dark elsewhere
    if (f * d.r < 2 * 2 * 256) {
      v += dx + dy < 0 ? 2 * L : -L;
    }
  }
  return v;
}

/* Fumée: ribbons of smoke over a dark room, each with a bright thread. */
static int smoke(int x, int y, bool soft) {
  int v = 2 * L + L / 2 - y * (2 * L) / 240;
  struct Ribbon {
    int16_t y, amp, period, phase, halfWidth, light;
  };
  constexpr Ribbon ribbons[] = {{70, 34, 410, 100, 30, 4 * L},
                                {138, 46, 300, 620, 22, 3 * L},
                                {196, 28, 520, 300, 34, 5 * L / 2},
                                {30, 18, 250, 800, 14, 2 * L}};
  for (const Ribbon& r : ribbons) {
    int center = r.y + r.amp * isin(x * 1024 / r.period + r.phase) / 256;
    int d = y > center ? y - center : center - y;
    int w = soft ? r.halfWidth * 3 / 2 + 8 : r.halfWidth;
    if (d >= w) {
      continue;
    }
    if (soft) {
      v += r.light * (w - d) / w * (w - d) / w * 4 / 5;
    } else {
      v += r.light * (w - d) / w;
      if (d <= 1) {
        v += 3 * L / 2;
      }
    }
  }
  return v;
}

/* Minuit: the night side of a planet rising under a field of stars, its
 * atmosphere a thin bright arc. */
static int midnight(int x, int y, bool soft) {
  int v = y * L / 240;
  constexpr int cx = 190, cy = 530, r = 370;
  int dx = x - cx, dy = y - cy;
  float d = sqrtf(static_cast<float>(dx * dx + dy * dy));
  int glow = soft ? 54 : 26;
  if (d > r) {
    float t = 1.f - (d - r) / glow;
    if (t > 0) {
      v += static_cast<int>(7 * L * t * t);
    }
    if (!soft && d > r + 6) {
      // One star at most per 14 x 14 cell, at a place of its own
      uint32_t h = hash(x / 14, y / 14);
      int sx = x / 14 * 14 + (h & 15) % 14;
      int sy = y / 14 * 14 + ((h >> 4) & 15) % 14;
      if ((h >> 8) % 100 < 38) {
        int light = 6 * L + static_cast<int>((h >> 16) % 7) * L;
        if (x == sx && y == sy) {
          v = light;
        } else if ((h >> 24) % 10 == 0 &&
                   ((x == sx && (y == sy - 1 || y == sy + 1)) ||
                    (y == sy && (x == sx - 1 || x == sx + 1)))) {
          v = light / 2;
        }
      }
    }
    return v;
  }
  int depth = static_cast<int>(r - d);
  int rim = soft ? 64 : 40;
  int body = L + L / 2;
  if (depth < rim) {
    int t = (rim - depth) * 256 / rim;
    body += (9 * L - body) * t / 256 * t / 256;
  }
  if (!soft && isin(depth * 1024 / 26) > 200 && depth > 8) {
    body += L * 3 / 4;  // the faint bands of its clouds
  }
  return body;
}

/* Étain: ranges of mountains under a low pewter sun, the nearer the darker,
 * each crest lit by a thin line. */
static int pewter(int x, int y, bool soft) {
  int v = 12 * L + L / 2 - y * (3 * L) / 200;
  {
    constexpr int sx = 236, sy = 62, sr = 20;
    int dx = x - sx, dy = y - sy;
    float d = sqrtf(static_cast<float>(dx * dx + dy * dy));
    if (!soft && d <= sr) {
      v = 15 * L;
    } else {
      float t = 1.f - (d - (soft ? 0 : sr)) / (soft ? 70.f : 44.f);
      if (t > 0) {
        v += static_cast<int>(2 * L * t * t);
      }
    }
  }
  struct Range {
    int16_t base, amp, period, phase, phase2, level;
  };
  constexpr Range ranges[] = {{116, 22, 260, 140, 500, 17 * L / 2},
                              {146, 18, 190, 700, 90, 13 * L / 2},
                              {174, 16, 150, 330, 800, 9 * L / 2},
                              {204, 13, 120, 900, 260, 5 * L / 2}};
  for (const Range& r : ranges) {
    int crest = r.base + r.amp * isin(x * 1024 / r.period + r.phase) / 256 +
                r.amp / 2 * isin(x * 2400 / r.period + r.phase2) / 256;
    if (soft) {
      int cover = clampi((y - crest + 10) * 256 / 20, 0, 256);
      v += (r.level - v) * cover / 256;
    } else if (y >= crest) {
      v = y == crest ? r.level + 3 * L / 2 : r.level;
    }
  }
  return v;
}

static int wallpaper(int theme, int x, int y, bool soft) {
  switch (theme) {
    case 0:
      return frost(x, y, soft);
    case 1:
      return smoke(x, y, soft);
    case 2:
      return midnight(x, y, soft);
    default:
      return pewter(x, y, soft);
  }
}

/* The wallpaper along a row: [n] values from (x, y), the very ones the
 * functions above give pixel by pixel, for much less. Givre finds once per row
 * where each disc crosses it; Minuit skips the planet's maths over the sky,
 * where most of its pixels are, and hashes each cell of stars once. */
static void frostRow(int x, int y, int n, bool soft, int16_t* v) {
  /* The slope, (x + y) * 3L / 560 = (x + y) * 48 / 35, a step at a time:
   * each pixel adds 48 / 35, one and 13 / 35 */
  static_assert(3 * L * 35 == 560 * 48);
  int s = x + y;
  if (s < 0) {
    // Off the screen, rounded toward zero: as it was
    for (int i = 0; i < n; i++) {
      v[i] = 14 * L + L / 2 - (x + i + y) * (3 * L) / 560;
    }
  } else {
    int q = s * 48 / 35, r = s * 48 % 35;
    for (int i = 0; i < n; i++) {
      v[i] = 14 * L + L / 2 - q;
      q++;
      r += 13;
      if (r >= 35) {
        q++;
        r -= 35;
      }
    }
  }
  for (const Disc& d : k_discs) {
    int dy = y - d.y;
    int r = soft ? d.r + 24 : d.r;
    int r2 = r * r;
    // The disc covers the pixels whose dx * dx is under [room]
    int room = r2 - dy * dy;
    if (room <= 0) {
      continue;
    }
    int w = static_cast<int>(sqrtf(static_cast<float>(room)));
    while (w > 0 && w * w >= room) {
      w--;
    }
    while ((w + 1) * (w + 1) < room) {
      w++;
    }
    int from = d.x - w > x ? d.x - w : x;
    int to = d.x + w < x + n - 1 ? d.x + w : x + n - 1;
    /* (r2 - d2) * 256 / r2 without a division: a multiplication by 2^40 / r2,
     * rounded up, then a shift, is exact for numerators under 2^23 */
    uint32_t inverse = ((uint64_t(1) << 40) + r2 - 1) / r2;
    for (int px = from; px <= to; px++) {
      int dx = px - d.x;
      uint32_t numerator = (room - dx * dx) * 256;
      int f = static_cast<int>((uint64_t(numerator) * inverse) >> 40);
      int add;
      if (soft) {
        add = d.amp * f / 256 * f / 256 * 3 / 4;
      } else {
        add = d.amp * (128 + f / 2) / 256;
        if (f * d.r < 2 * 2 * 256) {
          add += dx + dy < 0 ? 2 * L : -L;
        }
      }
      v[px - x] += add;
    }
  }
}

static void midnightRow(int x, int y, int n, bool soft, int16_t* v) {
  constexpr int cx = 190, cy = 530, r = 370;
  int base = y * L / 240;
  int dy = y - cy;
  int glow = soft ? 54 : 26;
  // Beyond it, no glow: only the sky, and its stars (further than r + 6)
  int far2 = (r + glow) * (r + glow);
  bool cell = false;
  int cellX = 0, sx = 0, sy = 0, light = 0;
  bool star = false, cross = false;
  for (int i = 0; i < n; i++) {
    int px = x + i;
    int dx = px - cx;
    if (dx * dx + dy * dy < far2) {
      v[i] = midnight(px, y, soft);
      continue;
    }
    int value = base;
    if (!soft) {
      if (!cell || px / 14 != cellX) {
        cell = true;
        cellX = px / 14;
        uint32_t h = hash(cellX, y / 14);
        sx = cellX * 14 + (h & 15) % 14;
        sy = y / 14 * 14 + ((h >> 4) & 15) % 14;
        star = (h >> 8) % 100 < 38;
        light = 6 * L + static_cast<int>((h >> 16) % 7) * L;
        cross = (h >> 24) % 10 == 0;
      }
      if (star) {
        if (px == sx && y == sy) {
          value = light;
        } else if (cross && ((px == sx && (y == sy - 1 || y == sy + 1)) ||
                             (y == sy && (px == sx - 1 || px == sx + 1)))) {
          value = light / 2;
        }
      }
    }
    v[i] = value;
  }
}

/* The soft wallpapers, under the panes, are smooth: they are kept as their
 * values on a grid, every k_step pixels from -k_step, and each pixel blends
 * the four around it. A pixel then costs a few operations, where working the
 * wallpaper out took hundreds of ns on the calculator, and most of what apps
 * draw is panes. Minuit's soft planet has a sharp rim: its inside and its
 * outside each have a grid, carried on smoothly past the rim, and a pixel
 * takes the one of its side. Fumée and Étain, not offered, have none. */
constexpr int k_step = 8;
constexpr int k_gridColumns = 320 / k_step + 3;
constexpr int k_gridRows = 240 / k_step + 3;
struct Grid {
  int16_t v[k_gridRows][k_gridColumns];
};

constexpr double squareRoot(double a) {
  double x = a > 1 ? a : 1;
  for (int i = 0; i < 40; i++) {
    x = (x + a / x) / 2;
  }
  return a > 0 ? x : 0;
}

template <typename F>
constexpr Grid makeGrid(F f) {
  Grid g{};
  for (int j = 0; j < k_gridRows; j++) {
    for (int i = 0; i < k_gridColumns; i++) {
      double v = f(i * k_step - k_step, j * k_step - k_step);
      g.v[j][i] = static_cast<int16_t>(v < 0 ? v - 0.5 : v + 0.5);
    }
  }
  return g;
}

constexpr int k_planetX = 190, k_planetY = 530, k_planetR = 370;
/* The distance to the planet's center, kept within [from, to]. Each grid is
 * only blended within a cell of the rim on its side: past it, the sky's
 * would overflow, inside, the planet's */
constexpr double planetDistance(int x, int y, double from, double to) {
  double dx = x - k_planetX, dy = y - k_planetY;
  double d = squareRoot(dx * dx + dy * dy);
  return d < from ? from : (d > to ? to : d);
}

constexpr Grid k_frostSoft =
    makeGrid([](int x, int y) -> double { return frost(x, y, true); });
// As midnight(soft): the sky and the glow of the rim, then the planet's body
constexpr Grid k_midnightSky = makeGrid([](int x, int y) -> double {
  double t =
      1. - (planetDistance(x, y, k_planetR - 32, 1e9) - k_planetR) / 54.;
  return y * L / 240 + (t > 0 ? 7. * L * t * t : 0.);
});
constexpr Grid k_midnightPlanet = makeGrid([](int x, int y) -> double {
  double depth = k_planetR - planetDistance(x, y, 0, k_planetR + 32);
  double body = L + L / 2;
  if (depth < 64) {
    double t = (64 - depth) / 64;
    body += (9 * L - body) * t * t;
  }
  return body;
});

/* A row of [grid]: its values between its two rows around y, weighted, from
 * the column left of [x] to the one right of [x + n - 1] */
struct GridRow {
  constexpr static int k_last = (k_gridColumns - 1) * k_step - 1;
  GridRow(const Grid& grid, int x, int y, int n) {
    int w = clampi(y + k_step, 0, (k_gridRows - 1) * k_step - 1);
    int j = w / k_step, fy = w % k_step;
    first = clampi(x + k_step, 0, k_last) / k_step;
    int last = clampi(x + n - 1 + k_step, 0, k_last) / k_step + 1;
    count = last - first + 1;
    for (int c = first; c <= last; c++) {
      column[c - first] =
          grid.v[j][c] * (k_step - fy) + grid.v[j + 1][c] * fy;
    }
  }
  // The values of pixels [from, to] of the row, into v[from - x]...
  void fill(int x, int from, int to, int16_t* v) const {
    for (int px = from; px <= to; px++) {
      unsigned u = clampi(px + k_step, 0, k_last);
      int c = u / k_step - first, fx = u % k_step;
      // Scaled by k_step * k_step = 64, rounded
      int scaled = column[c] * k_step + (column[c + 1] - column[c]) * fx;
      v[px - x] = (scaled + 32) >> 6;
    }
  }
  int first, count;
  int column[k_gridColumns];
};
static_assert(k_step * k_step == 64);

/* The pixels of [n] from (x, y) inside the planet, [from, to], if any. It
 * covers those whose dx * dx is at most [room]: as midnight(), outside where
 * sqrtf(d2) > r, exactly where d2 > r * r. */
static bool planetSpan(int x, int y, int n, int* from, int* to) {
  int dy = y - k_planetY;
  int room = k_planetR * k_planetR - dy * dy;
  if (room < 0) {
    return false;
  }
  int w = static_cast<int>(sqrtf(static_cast<float>(room)));
  while (w > 0 && w * w > room) {
    w--;
  }
  while ((w + 1) * (w + 1) <= room) {
    w++;
  }
  *from = k_planetX - w > x ? k_planetX - w : x;
  *to = k_planetX + w < x + n - 1 ? k_planetX + w : x + n - 1;
  return *from <= *to;
}

static void softRow(int theme, int x, int y, int n, int16_t* v) {
  if (theme == 0) {
    GridRow(k_frostSoft, x, y, n).fill(x, x, x + n - 1, v);
    return;
  }
  GridRow sky(k_midnightSky, x, y, n);
  int from, to;
  if (!planetSpan(x, y, n, &from, &to)) {
    sky.fill(x, x, x + n - 1, v);
    return;
  }
  sky.fill(x, x, from - 1, v);
  GridRow(k_midnightPlanet, x, y, n).fill(x, from, to, v);
  sky.fill(x, to + 1, x + n - 1, v);
}

/* A pane over a grid, pixels [from, to] of a row from [x], straight to the
 * grays: the columns of [row] seen through the pane, then each pixel one step
 * further within its cell. This loop is what most of what apps draw costs.
 * [bayer] is the dither of the row by x & 3, scaled as the values (by 64). */
static void paneRow(const GridRow& row, int x, int from, int to, int tint,
                    int see, const int* bayer, const KDColor* grays,
                    KDColor* out) {
  int mapped[k_gridColumns];
  for (int c = 0; c < row.count; c++) {
    mapped[c] = tint * k_step + (((row.column[c] - tint * k_step) * see) >> 8);
  }
  const int b0 = bayer[0], b1 = bayer[1], b2 = bayer[2], b3 = bayer[3];
  const int bmin = std::min({b0, b1, b2, b3}), bmax = std::max({b0, b1, b2, b3});
  constexpr int k_top = k_numberOfLevels << 14;
  int px = from;
  while (px <= to) {
    int u = px + k_step;
    bool clamped = u < 0 || u > GridRow::k_last;
    u = clampi(u, 0, GridRow::k_last);
    int c = u / k_step - row.first, fx = u % k_step;
    int step = mapped[c + 1] - mapped[c];
    int value = mapped[c] * k_step + step * fx;
    int stop = clamped ? px : std::min(to, px + k_step - 1 - fx);
    int n = stop - px + 1;
    KDColor* o = out + (px - x);
    int end = value + step * (n - 1);
    // Within the 16 grays whatever the dither: no clamping
    bool inside = std::min(value, end) + bmin >= 0 &&
                  std::max(value, end) + bmax < k_top;
    if (inside && n == k_step) {
      /* A whole cell: it starts at a multiple of 8 (fx is 0), so its dither
       * is b0 b1 b2 b3 twice. Most pixels go this way. */
      o[0] = grays[(value + b0) >> 14];
      o[1] = grays[(value + step + b1) >> 14];
      o[2] = grays[(value + 2 * step + b2) >> 14];
      o[3] = grays[(value + 3 * step + b3) >> 14];
      o[4] = grays[(value + 4 * step + b0) >> 14];
      o[5] = grays[(value + 5 * step + b1) >> 14];
      o[6] = grays[(value + 6 * step + b2) >> 14];
      o[7] = grays[(value + 7 * step + b3) >> 14];
    } else if (inside) {
      for (int k = 0; k < n; k++, value += step) {
        o[k] = grays[(value + bayer[(px + k) & 3]) >> 14];
      }
    } else {
      for (int k = 0; k < n; k++, value += step) {
        o[k] = grays[clampi((value + bayer[(px + k) & 3]) >> 14, 0,
                            k_numberOfLevels - 1)];
      }
    }
    px = stop + 1;
  }
}

static int softPixel(int theme, int x, int y) {
  int16_t v;
  softRow(theme, x, y, 1, &v);
  return v;
}

static bool hasGrid(int theme) { return theme == 0 || theme == 2; }

static void wallpaperRow(int theme, int x, int y, int n, bool soft,
                         int16_t* v) {
  if (soft && hasGrid(theme)) {
    softRow(theme, x, y, n, v);
  } else if (theme == 0) {
    frostRow(x, y, n, soft, v);
  } else if (theme == 2) {
    midnightRow(x, y, n, soft, v);
  } else {
    // Fumée and Étain are not offered: pixel by pixel
    for (int i = 0; i < n; i++) {
      v[i] = wallpaper(theme, x + i, y, soft);
    }
  }
}

/* How each kind of glass shows the wallpaper: tinted toward a level (in
 * sixteenths), letting [see] / 256 of the blurred wallpaper through. Wall is
 * the wallpaper itself. */
struct Pane {
  uint8_t tint, see;
};
constexpr Pane k_panes[k_numberOfThemes][k_numberOfSurfaces] = {
    // Wall, Soft, Panel, Raised, Chrome, Sheet, Well, Dim
    {{0, 0},
     {240, 220},
     {240, 92},
     {240, 40},
     {224, 110},
     {240, 56},
     {176, 150},
     {96, 110}},  // Givre
    {{0, 0},
     {0, 230},
     {96, 110},
     {128, 92},
     {32, 120},
     {80, 70},
     {16, 130},
     {0, 120}},  // Fumée
    {{0, 0},
     {0, 230},
     {16, 110},
     {48, 92},
     {0, 100},
     {16, 60},
     {0, 120},
     {0, 90}},  // Minuit
    {{0, 0},
     {240, 220},
     {224, 100},
     {240, 52},
     {48, 70},
     {224, 60},
     {128, 140},
     {64, 120}},  // Étain
};

constexpr uint8_t k_bayer[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static int value(KDColor surface, int x, int y) {
  uint16_t code = static_cast<uint16_t>(surface);
  int theme = (code >> 3) & 3;
  int kind = code & 7;
  if (kind == static_cast<int>(Surface::Wall)) {
    return wallpaper(theme, x, y, false);
  }
  const Pane& pane = k_panes[theme][kind];
  int tint = pane.tint * 16;
  int soft = hasGrid(theme) ? softPixel(theme, x, y)
                            : wallpaper(theme, x, y, true);
  return tint + (soft - tint) * pane.see / 256;
}

#if !PLATFORM_DEVICE
unsigned long g_simPixels = 0;  // shortcut: test only
#endif
KDColor Pixel(KDColor surface, int x, int y) {
  if (!IsSurface(surface)) {
    return surface;
  }
#if !PLATFORM_DEVICE
  g_simPixels++;
#endif
  uint16_t code = static_cast<uint16_t>(surface);
  if ((code & 7) != static_cast<int>(Surface::Wall) && hasGrid((code >> 3) & 3)) {
    // As Row draws it, which a pane's neighbors may be drawn with
    KDColor pixel;
    Row(surface, x, y, 1, &pixel);
    return pixel;
  }
  int v = value(surface, x, y) + k_bayer[y & 3][x & 3] * 16 + 8;
  return Gray(clampi(v >> 8, 0, k_numberOfLevels - 1));
}

void Block(KDColor surface, int x, int y, int w, int h, KDColor* out) {
  if (!IsSurface(surface)) {
    for (int i = 0; i < w * h; i++) {
      out[i] = surface;
    }
    return;
  }
  constexpr int k_chunk = 320;
  if (w > k_chunk) {
    for (int j = 0; j < h; j++) {
      Row(surface, x, y + j, w, out + j * w);
    }
    return;
  }
  uint16_t code = static_cast<uint16_t>(surface);
  int theme = (code >> 3) & 3;
  int kind = code & 7;
  bool wall = kind == static_cast<int>(Surface::Wall);
  bool grid = !wall && hasGrid(theme);
  const Pane& pane = k_panes[theme][kind];
  int tint = pane.tint * 16, see = pane.see;
  /* Read from the flash once for the whole block: the loops below are what a
   * pixel costs. The dither of each row by y & 3, then x & 3 */
  int bayers[4][4];
  for (int j = 0; j < 4; j++) {
    for (int i = 0; i < 4; i++) {
      bayers[j][i] = (k_bayer[j][i] * 16 + 8) * (grid ? k_step * k_step : 1);
    }
  }
  KDColor grays[k_numberOfLevels];
  for (int i = 0; i < k_numberOfLevels; i++) {
    grays[i] = k_grays[i];
  }
#if !PLATFORM_DEVICE
  Ion::Display::g_simCount[grid ? 4 : 5] += w * h;
#endif
  int last = x + w - 1;
  for (int Y = y; Y < y + h; Y++, out += w) {
    const int* bayer = bayers[Y & 3];
    if (grid) {
      if (theme == 0) {
        paneRow(GridRow(k_frostSoft, x, Y, w), x, x, last, tint, see, bayer,
                grays, out);
        continue;
      }
      // Minuit: the planet's grid over the pixels inside its rim
      GridRow sky(k_midnightSky, x, Y, w);
      int from, to;
      if (!planetSpan(x, Y, w, &from, &to)) {
        paneRow(sky, x, x, last, tint, see, bayer, grays, out);
        continue;
      }
      paneRow(sky, x, x, from - 1, tint, see, bayer, grays, out);
      paneRow(GridRow(k_midnightPlanet, x, Y, w), x, from, to, tint, see,
              bayer, grays, out);
      paneRow(sky, x, to + 1, last, tint, see, bayer, grays, out);
      continue;
    }
    int16_t v[k_chunk];
    wallpaperRow(theme, x, Y, w, !wall, v);
    for (int i = 0; i < w; i++) {
      int value = wall ? v[i] : tint + (v[i] - tint) * see / 256;
      int level = (value + bayer[(x + i) & 3]) >> 8;
      out[i] = grays[clampi(level, 0, k_numberOfLevels - 1)];
    }
  }
}

void Row(KDColor surface, int x, int y, int n, KDColor* out) {
  constexpr int k_chunk = 320;
  for (; n > k_chunk; n -= k_chunk, x += k_chunk, out += k_chunk) {
    Block(surface, x, y, k_chunk, 1, out);
  }
  Block(surface, x, y, n, 1, out);
}

KDColor Flat(KDColor surface) {
  if (!IsSurface(surface)) {
    return surface;
  }
  return Gray(clampi((value(surface, 160, 120) + L / 2) >> 8, 0, 15));
}

uint8_t Level(KDColor color) {
  if (IsSurface(color)) {
    color = Flat(color);
  }
  uint16_t c = static_cast<uint16_t>(color);
  // Luminance, 0 to 255, from the 5-6-5 channels
  int luma = ((c >> 11) * 630 + ((c >> 5) & 63) * 608 + (c & 31) * 240) >> 8;
  return clampi((luma * 15 + 127) / 255, 0, 15);
}

KDColor Quantize(KDColor color) { return Gray(Level(color)); }

void ColorizeGlyph(const uint8_t* grayscales, int bitsPerPixel, KDColor* out,
                   int width, int height, KDColor glyphColor, KDColor surface,
                   int x, int y, GlyphBlends* blends) {
  int max = (1 << bitsPerPixel) - 1;
  // The level of each gray, by its 5 bits of red
  constexpr auto levelOfRed = [] {
    struct {
      uint8_t v[32] = {};
    } t;
    for (int l = 0; l < k_numberOfLevels; l++) {
      t.v[static_cast<uint16_t>(Gray(l)) >> 11] = l;
    }
    return t;
  }();
  // The surface under the glyph, worked out at once
  constexpr int k_maxPixels = 256;
  bool block = width * height <= k_maxPixels;
  KDColor background[k_maxPixels];
  if (block) {
    Block(surface, x, y, width, height, background);
  }
  /* [out] shares its memory with [grayscales] (KDFont::GlyphBuffer is a
   * union): filled from its last pixel, it never covers a coverage value not
   * read yet. */
  for (int p = width * height - 1; p >= 0; p--) {
    KDColor under = block ? background[p]
                          : Pixel(surface, x + p % width, y + p / width);
    int bit = p * bitsPerPixel;
    int gray = (grayscales[bit / 8] >> (8 - bitsPerPixel - bit % 8)) & max;
    if (gray == 0) {
      out[p] = under;
      continue;
    }
    int level = levelOfRed.v[static_cast<uint16_t>(under) >> 11];
    if (!(blends->known[level] >> gray & 1)) {
      blends->known[level] |= 1 << gray;
      blends->colors[level][gray] =
          Quantize(KDColor::Blend(glyphColor, under, gray * 255 / max));
    }
    out[p] = blends->colors[level][gray];
  }
}

__attribute__((weak)) bool Active() { return false; }

}  // namespace KDGlass
