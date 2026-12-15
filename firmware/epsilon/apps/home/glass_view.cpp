#if !PLATFORM_DEVICE
#endif
#include <apps/i18n.h>
#include <escher/glass.h>
#include <escher/rounded.h>
#include <ion/battery.h>
#include <ion/display.h>
#include <omg/memory.h>
#include <poincare/print.h>

#include <algorithm>
#include <cmath>
#if !PLATFORM_DEVICE
#include <stdlib.h>
#endif

#include <apps/apps_container.h>

#include "app.h"
#include "app_cell.h"
#include "controller.h"

using namespace Escher;

namespace Home {

/* Cooki glass: Home in the glass layouts. Everything is drawn here, on the
 * surfaces of the glass theme (kandinsky/glass.h): the wallpaper, the panes,
 * the text written over them. */

using S = KDGlass::Surface;


Controller::GlassView::GlassView(Controller* controller)
    : m_controller(controller),
      m_image(0, 0, nullptr, 0),
      m_firstRow(0),
      m_phase(0),
      m_amplitude(0),
      m_from{},
      m_now{},
      m_gliding(false),
      m_nameDirty(false) {
  m_icon.setBlendsOverScreen(true);
  m_icon.setSize(KDSize(k_iconWidth, k_iconHeight));
#if !PLATFORM_DEVICE
  // Screenshots: a pose of the floating icon, VIK_POSE=<ms>
  if (const char* pose = getenv("VIK_POSE")) {
    m_phase = atoi(pose);
    m_amplitude = 256;
  }
#endif
}

KDCoordinate Controller::GlassView::top() const {
  return m_controller->ownsBar() ? Metric::TitleBarHeight : 0;
}

int Controller::GlassView::dockStart() const {
  return std::clamp(selected() - k_dockSlots / 2, 0,
                    std::max(0, count() - k_dockSlots));
}

KDRect Controller::GlassView::heroFrame() const {
  return KDRect(76, top() + 12, 168, 132);
}

KDRect Controller::GlassView::stageFrame() const {
  KDRect hero = heroFrame();
  return KDRect(hero.x() + hero.width() / 2 - 42, hero.y() + 2, 84, 84);
}

// The 4 x 4 ordered dither, thresholds 0 to 15
constexpr static uint8_t k_bayer[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

/* How dark the shadow is at (dx, dy) from its center, 0 to 16 by an ellipse of
 * radii rx, ry: dense at its heart, fading to nothing at its rim */
static int shadowDensity(float dx, float dy, float rx, float ry) {
  if (std::fabs(dx) >= rx || std::fabs(dy) >= ry) {
    return 0;  // outside the ellipse: no division needed to say so
  }
  float d = (dx * dx) / (rx * rx) + (dy * dy) / (ry * ry);
  return d >= 1.f ? 0 : static_cast<int>(17.f * (1.f - d * d) + 0.5f);
}

/* Rows of [width] pixels from [x], composed one under the other in the end of
 * the scratch buffer the icons leave free, and sent a block at a time: the
 * screen takes a rectangle much faster than one row after the other. */
/* The scratch buffer: the full size icon kept, then room for the rest: an
 * icon being decoded, rows being composed, a slot of the dock */
constexpr int k_fullIconBytes = 16 + 55 * 56;
constexpr int k_scratchStart = 3 * k_fullIconBytes / 2;  // in pixels
constexpr int k_scratchFree =
    Wallpaper::State::k_cellWidth * Wallpaper::State::k_cellHeight -
    k_scratchStart;
static KDColor* scratchFree() {
  return App::app()->wallpaperState().cellPixels + k_scratchStart;
}

// The luma of a color, 0 to 254, and its gray level, as KDGlass::Level
static int luma(KDColor color) {
  uint16_t c = static_cast<uint16_t>(color);
  return ((c >> 11) * 630 + ((c >> 5) & 63) * 608 + (c & 31) * 240) >> 8;
}
static constexpr struct LumaLevels {
  uint8_t level[256];
  constexpr LumaLevels() : level() {
    for (int l = 0; l < 256; l++) {
      level[l] = (l * 15 + 127) / 255;
    }
  }
} k_lumaLevels;
static int levelOfLuma(int luma) {
  return k_lumaLevels.level[std::clamp(luma, 0, 255)];
}
// The luma of each gray level
static constexpr int k_grayLuma[16] = {0,   16,  32,  48,  67,  83,
                                       100, 116, 138, 154, 171, 187,
                                       206, 222, 238, 254};

/* Sends [pixels], made of the 16 grays already: on the screen, whole, as they
 * are, not brought to them again pixel by pixel */
static void pushGrays(KDContext* ctx, KDRect rect, const KDColor* pixels) {
  KDRect absolute = rect.translatedBy(ctx->origin());
  if (ctx == Ion::Display::Context::SharedContext &&
      absolute.intersectedWith(ctx->clippingRect()) == absolute) {
    Ion::Display::pushRect(absolute, pixels);
  } else {
    ctx->fillRectWithPixels(rect, pixels, nullptr);
  }
}

// The floating icon at full precision, after room for its rows: stageGrays
constexpr int k_stageSeeAt = 55 * 56;                              // in bytes
constexpr int k_stageGraysAt = 2 * k_scratchFree - 16 - 55 * 56;  // in bytes

class RowBlock {
 public:
  constexpr static int k_free = k_scratchFree;
  RowBlock(KDContext* ctx, KDCoordinate x, KDCoordinate y, KDCoordinate width,
           int room = k_free)
      : m_ctx(ctx),
        m_buffer(scratchFree()),
        m_x(x),
        m_y(y),
        m_width(width),
        m_capacity(room / width),
        m_rows(0) {}
  ~RowBlock() { flush(); }
  KDColor* next() {
    if (m_rows == m_capacity) {
      flush();
    }
    return m_buffer + m_width * m_rows++;
  }

 private:
  void flush() {
    if (m_rows > 0) {
      pushGrays(m_ctx, KDRect(m_x, m_y, m_width, m_rows), m_buffer);
      m_y += m_rows;
      m_rows = 0;
    }
  }
  KDContext* m_ctx;
  KDColor* m_buffer;
  KDCoordinate m_x, m_y, m_width;
  int m_capacity, m_rows;
};

template <int W, int H>
void Controller::GlassView::Levels<W, H>::prepare(KDColor s, KDPoint o) {
  if (surface == static_cast<uint16_t>(s) && origin == o) {
    return;
  }
  surface = static_cast<uint16_t>(s);
  origin = o;
  for (int i = 0; i < W * H; i++) {
    uint16_t c = KDGlass::Pixel(s, o.x() + i % W, o.y() + i / W);
    uint8_t level = 0;
    while (level < 15 && static_cast<uint16_t>(KDGlass::Gray(level)) != c) {
      level++;
    }
    if (i % 2 == 0) {
      levels[i / 2] = level;
    } else {
      levels[i / 2] |= level << 4;
    }
  }
}

void Controller::GlassView::fillWall(KDContext* ctx, KDRect rect) const {
  KDPoint o = ctx->origin();
  RowBlock rows(ctx, rect.x(), rect.y(), rect.width());
  for (int y = rect.y(); y <= rect.bottom(); y++) {
    KDColor* row = rows.next();
    for (int x = rect.x(); x <= rect.right(); x++) {
      row[x - rect.x()] = m_bandWall.at(o.x() + x, o.y() + y);
    }
  }
}

void Controller::GlassView::drawShadow(KDContext* ctx, KDPoint c, int rx,
                                       int ry) const {
  KDColor wall = Glass::Surface(S::Wall), dim = Glass::Surface(S::Dim);
  KDPoint o = ctx->origin();
  KDColor row[2 * 40];
  assert(rx <= 40);
  for (int dy = -ry; dy <= ry; dy++) {
    int y = c.y() + dy;
    for (int dx = -rx; dx < rx; dx++) {
      int x = c.x() + dx;
      bool dark = shadowDensity(dx + .5f, dy, rx, ry) >
                  k_bayer[(o.y() + y) & 3][(o.x() + x) & 3];
      row[dx + rx] = KDGlass::Pixel(dark ? dim : wall, o.x() + x, o.y() + y);
    }
    ctx->fillRectWithPixels(KDRect(c.x() - rx, y, 2 * rx, 1), row, nullptr);
  }
}

const void* Controller::GlassView::decodeIcon(KDContext* ctx,
                                              int position) const {
  constexpr int n = k_iconWidth * k_iconHeight;
  KDColor* temp = scratchFree();
  static_assert(3 * n <= 2 * k_scratchFree, "colors and transparencies");
  m_controller->setIconAtPosition(position, &m_icon, &m_image);
  /* Its colors, then its transparencies, as TransparentThemedImageView blends
   * them */
  const Image* image = m_icon.currentImage();
  if (image && image->hasTransparency() && image->width() == k_iconWidth &&
      image->height() == k_iconHeight && image->compressedPixelData() &&
      OMG::Memory::DecompressAtMost(image->compressedPixelData(),
                                    reinterpret_cast<uint8_t*>(temp),
                                    image->compressedPixelDataSize(),
                                    3 * n) == 3 * n) {
    m_decodedAsRenders = false;
    return image->compressedPixelData();
  }
  /* Otherwise drawn over black, its luma kept after it, then over white; not
   * kept */
  KDRect icon(stageFrame().origin(), k_iconWidth, k_iconHeight);
  uint8_t* lumas = reinterpret_cast<uint8_t*>(temp + n);
  for (int k = 0; k < 2; k++) {
    CellContext cell(temp, ctx->origin(), icon);
    cell.fillRect(icon, k == 0 ? KDBlack : KDWhite);
    cell.setOrigin(icon.origin().translatedBy(ctx->origin()));
    DrawRoundedIcon(&cell, KDRect(KDPointZero, icon.size()),
                    m_icon.currentImage() == &m_image, [&] {
      m_icon.drawRect(&cell, KDRect(KDPointZero, icon.size()));
    });
    for (int i = 0; k == 0 && i < n; i++) {
      lumas[i] = luma(temp[i]);
    }
  }
  m_decodedAsRenders = true;
  return nullptr;
}

void Controller::GlassView::iconPixel(int i, int* gray, int* see) const {
  constexpr int n = k_iconWidth * k_iconHeight;
  const KDColor* temp = scratchFree();
  const uint8_t* after = reinterpret_cast<const uint8_t*>(temp + n);
  if (m_decodedAsRenders) {
    // Over white, then the luma over black
    *gray = after[i];
    *see = std::clamp(luma(temp[i]) - *gray, 0, 255);
    return;
  }
  // As the icon blended over black and over white gives them
  uint8_t alpha = after[i];
  *gray = luma(KDColor::Blend(temp[i], KDBlack, alpha));
  *see = std::clamp(luma(KDColor::Blend(temp[i], KDWhite, alpha)) - *gray, 0,
                    255);
}

static uint32_t checkOf(const void* key) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(key)) *
             2654435761u ^
         0x5EED1C0Bu;
}

const Controller::GlassView::FullIcon* Controller::GlassView::fullIcon(
    KDContext* ctx, int position) const {
  static_assert(sizeof(FullIcon) <= k_fullIconBytes);
  static_assert(k_fullIcons == 3);
  FullIcon* icons[k_fullIcons];
  uint8_t* scratch =
      reinterpret_cast<uint8_t*>(App::app()->wallpaperState().cellPixels);
  for (int i = 0; i < k_fullIcons; i++) {
    icons[i] = reinterpret_cast<FullIcon*>(scratch + i * k_fullIconBytes);
  }
  m_controller->setIconAtPosition(position, &m_icon, &m_image);
  const Image* image = m_icon.currentImage();
  const void* key = image ? image->compressedPixelData() : nullptr;
  FullIcon* oldest = icons[0];
  for (FullIcon* icon : icons) {
    bool valid = icon->key && icon->check == checkOf(icon->key);
    if (key && valid && icon->key == key) {
      icon->used = ++m_iconClock;
      return icon;
    }
    if (!valid) {
      icon->used = 0;  // written over by another view
    }
    if (icon->used < oldest->used) {
      oldest = icon;
    }
  }
  FullIcon* icon = oldest;
  key = decodeIcon(ctx, position);
  for (int i = 0; i < k_iconWidth * k_iconHeight; i++) {
    int g, t;
    iconPixel(i, &g, &t);
    icon->pixels[i] = levelOfLuma(g) << 4 | levelOfLuma(t);
  }
  icon->key = key;
  icon->check = checkOf(key);
  icon->used = ++m_iconClock;
  return icon;
}

const uint8_t* Controller::GlassView::stageGrays(KDContext* ctx,
                                                const FullIcon* icon,
                                                const uint8_t** see) const {
  // Written from the last, the grays stay past the colors still to be read
  static_assert(k_stageGraysAt + 16 >= 2 * k_iconWidth * k_iconHeight);
  uint8_t* free = reinterpret_cast<uint8_t*>(scratchFree());
  struct Header {
    const void* key;
    uint32_t check;
  };
  static_assert(sizeof(Header) <= 16);
  /* Before what it vouches for: whatever writes in the scratch buffer from its
   * start covers it first */
  Header* header = reinterpret_cast<Header*>(free + k_stageSeeAt - 16);
  uint8_t* grays = free + k_stageGraysAt + 16;
  /* The see-through right after the colors of an icon of half the size: a
   * see-through never covers a color or a transparency still to be read */
  constexpr int n = k_iconWidth * k_iconHeight;
  static_assert(k_stageSeeAt == n && k_stageSeeAt + n <= 2 * n);
  uint8_t* sees = free + k_stageSeeAt;
  *see = sees;
  if (icon->key && header->key == icon->key &&
      header->check == ~checkOf(icon->key)) {
    return grays;
  }
  decodeIcon(ctx, selected());
  /* From the last pixel: a gray never covers what is still to be read, the
   * colors and transparencies lying before it */
  for (int i = k_iconWidth * k_iconHeight - 1; i >= 0; i--) {
    int g, t;
    iconPixel(i, &g, &t);
    grays[i] = g;
    sees[i] = t;
  }
  header->key = icon->key;
  header->check = ~checkOf(icon->key);
  return grays;
}

/* A game's floating icon, as the game's file holds it: its colors, then how
 * opaque each pixel is. Above them, the rows of the stage; the colors fill the
 * scratch buffer to its end, after a header, before them, that whatever writes
 * from the start covers first. */
constexpr int k_colorHeaderAt = 2 * k_scratchFree - 16 - 3 * 55 * 56;  // bytes
static_assert(k_colorHeaderAt >= 2 * 84 * 4, "rows of the stage");

const KDColor* Controller::GlassView::iconColors(int position,
                                                const uint8_t** alpha) const {
  constexpr int n = k_iconWidth * k_iconHeight;
  m_controller->setIconAtPosition(position, &m_icon, &m_image);
  const Image* image = m_icon.currentImage();
  const void* key = image ? image->compressedPixelData() : nullptr;
  if (image != &m_image || !key) {
    return nullptr;  // a built-in app
  }
  uint8_t* free = reinterpret_cast<uint8_t*>(scratchFree());
  struct Header {
    const void* key;
    uint32_t check;
  };
  Header* header = reinterpret_cast<Header*>(free + k_colorHeaderAt);
  KDColor* colors = reinterpret_cast<KDColor*>(free + k_colorHeaderAt + 16);
  uint8_t* alphas = reinterpret_cast<uint8_t*>(colors + n);
  *alpha = alphas;
  uint32_t check = checkOf(key) ^ 0xC0105u;
  if (header->key == key && header->check == check) {
    return colors;
  }
  header->key = nullptr;
  int size = OMG::Memory::DecompressAtMost(
      image->compressedPixelData(), reinterpret_cast<uint8_t*>(colors),
      image->compressedPixelDataSize(), 3 * n);
  if (size == 2 * n) {
    /* Made for an older firmware: opaque, with white corners. Rounded as
     * DrawRoundedIcon rounds it. */
    constexpr KDCoordinate R = 12;
    constexpr static KDMask<R> corner = KDMakeRoundedCorner<R>();
    for (int y = 0; y < k_iconHeight; y++) {
      for (int x = 0; x < k_iconWidth; x++) {
        int cx = x < R ? x : k_iconWidth - 1 - x;
        int cy = y < R ? y : k_iconHeight - 1 - y;
        alphas[y * k_iconWidth + x] =
            cx < R && cy < R ? 255 - corner.m_mask[cy][cx] : 255;
      }
    }
  } else if (size != 3 * n) {
    return nullptr;
  }
  header->key = key;
  header->check = check;
  return colors;
}

const Controller::GlassView::HalfIcon* Controller::GlassView::halfIcon(
    KDContext* ctx, int position) const {
  m_controller->setIconAtPosition(position, &m_icon, &m_image);
  const Image* image = m_icon.currentImage();
  const void* key = image ? image->compressedPixelData() : nullptr;
  HalfIcon* oldest = &m_halfIcons[0];
  for (HalfIcon& icon : m_halfIcons) {
    if (key && icon.key == key) {
      icon.used = ++m_iconClock;
      return &icon;
    }
    if (icon.used < oldest->used) {
      oldest = &icon;
    }
  }
  HalfIcon* icon = oldest;
  icon->key = decodeIcon(ctx, position);
  icon->used = ++m_iconClock;
  for (int y = 0; y < k_halfHeight; y++) {
    for (int x = 0; x < k_halfWidth; x++) {
      int gray = 0, see = 0;
      for (int dy = 0; dy < 2; dy++) {
        for (int dx = 0; dx < 2; dx++) {
          int g, t;
          iconPixel((2 * y + dy) * k_iconWidth + 2 * x + dx, &g, &t);
          gray += g;
          see += t;
        }
      }
      icon->pixels[y * k_halfWidth + x] =
          levelOfLuma((gray + 2) / 4) << 4 | levelOfLuma((see + 2) / 4);
    }
  }
  return icon;
}

void Controller::GlassView::drawStage(KDContext* ctx) const {
  const GlassTokens& t = Glass::Tokens();
  KDRect stage = stageFrame();
  const uint8_t* alpha = nullptr;
  const KDColor* colors = iconColors(selected(), &alpha);
  const uint8_t* see = nullptr;
  const uint8_t* grays =
      colors ? nullptr : stageGrays(ctx, fullIcon(ctx, selected()), &see);

  /* The pose. The tile turns by [angle] about its vertical axis: it narrows,
   * its nearer side grows taller than the farther one, and its edge, [depth]
   * thick, shows on one side. It rises by [lift] and its shadow shrinks. */
  constexpr float pi = 3.14159265f;
  float a = m_amplitude / 256.f;
  float time = static_cast<float>(m_phase);
  float angle = a * 0.42f * std::sin(2.f * pi * time / 3400.f);
  float bob = a * 3.f * std::sin(2.f * pi * time / 2300.f);
  float lift = m_controller->m_moving ? 6.f : 0.f;
  float s = std::cos(angle), sine = std::sin(angle);
  float keystone = 0.10f * sine;
  float side = 7.f * sine;  // screen px, signed: where the edge shows
  // The glint: a slanted band of light crossing the tile now and then
  float glint = std::fmod(time, 5200.f) / 1400.f * 90.f - 20.f;
  bool glinting = a > 0.f && glint < 75.f;

  constexpr float hw = k_iconWidth / 2.f, hh = k_iconHeight / 2.f;
  float cx = stage.x() + stage.width() / 2.f;
  float cy = stage.y() + 3.f + hh - bob - lift;
  KDPoint shadowCenter(stage.x() + stage.width() / 2, stage.bottom() - 7);
  float height = (bob + lift + 3.f) / 12.f;  // 0 at the lowest
  float rx = 25.f * (1.f - 0.25f * height) * (0.8f + 0.2f * s);
  float ry = 5.5f * (1.f - 0.2f * height);
  int edgeLevel = t.lineStrong;

  KDColor dim = Glass::Surface(S::Dim);
  KDPoint o = ctx->origin();
  m_bandWall.prepare(Glass::Surface(S::Wall),
                     bandFrame().origin().translatedBy(o));
  RowBlock rows(ctx, stage.x(), stage.y(), stage.width(),
                (colors ? k_colorHeaderAt : k_stageSeeAt - 16) /
                    static_cast<int>(sizeof(KDColor)));
  auto sample = [&](float dx, float dy, int* u, int* v) {
    float fu = dx / s + hw;
    float fv = dy / (1.f + keystone * dx / hw) + hh;
    *u = static_cast<int>(std::floor(fu));
    *v = static_cast<int>(std::floor(fv));
    return *u >= 0 && *u < k_iconWidth && *v >= 0 && *v < k_iconHeight;
  };
  // Opaque where less than half of what is under shows through
  auto opaque = [&](int i) { return colors ? alpha[i] >= 128 : see[i] < 128; };
  // A game's color, made [light] brighter, over a gray of luma [under]
  auto shade = [&](int i, int light, int under) {
    KDColor c = colors[i];
    int a = alpha[i];
    auto channel = [&](int v) {
      return std::clamp(v * a / 255 + under * (255 - a) / 255 + light, 0, 255);
    };
    return KDColor::RGB888(channel(c.red()), channel(c.green()),
                           channel(c.blue()));
  };
  /* Where the tile or its edge can be: outside, no sampling (2 px to spare
   * from the rounding; the keystone stretches a column by 5 % at most) */
  float reachX = s * hw + 2.f, reachY = 1.06f * hh + 2.f;
  float tileLeft = cx + std::min(0.f, side) - reachX;
  float tileRight = cx + std::max(0.f, side) + reachX;
  for (int y = stage.y(); y < stage.bottom() + 1; y++) {
    int Y = o.y() + y;
    KDColor* row = rows.next();
    float dy = y + .5f - cy;
    bool tileRow = std::fabs(dy) < reachY;
    for (int x = stage.x(), end = stage.right() + 1; x < end; x++) {
      int X = o.x() + x;
      float dx = x + .5f - cx;
      // The wallpaper, or the shadow on it
      bool dark = shadowDensity(x + .5f - shadowCenter.x(),
                                y - shadowCenter.y(), rx, ry) >
                  k_bayer[Y & 3][X & 3];
      int back = dark ? KDGlass::Level(KDGlass::Pixel(dim, X, Y))
                      : m_bandWall.level(X, Y);
      int u, v;
      int out = back;
      if (!tileRow || x + .5f < tileLeft || x + .5f > tileRight) {
        // nothing of the tile here
      } else if (sample(dx, dy, &u, &v) && opaque(v * k_iconWidth + u)) {
        int i = v * k_iconWidth + u;
        // The light: brighter as the face turns toward it, and the glint
        int light = static_cast<int>(-28.f * sine);
        if (glinting) {
          float band = u + 0.6f * v - glint;
          if (band > -5.f && band < 5.f) {
            light += static_cast<int>(a * (60.f - 12.f * std::fabs(band)));
          }
        }
        if (colors) {
          row[x - stage.x()] = shade(i, light, k_grayLuma[back]);
          continue;
        }
        out = levelOfLuma(std::clamp(
            grays[i] + k_grayLuma[back] * see[i] / 255 + light, 0,
            255));
      } else if (std::fabs(side) >= 1.f &&
                 sample(dx - side, dy, &u, &v) &&
                 opaque(v * k_iconWidth + u)) {
        // The edge of the tile: its own color, in the shade
        int i = v * k_iconWidth + u;
        if (colors) {
          // Its colors darkened to a third, the edge's gray added
          KDColor c = colors[i];
          int e = k_grayLuma[edgeLevel] / 3;
          row[x - stage.x()] = KDColor::RGB888(c.red() / 3 + e, c.green() / 3 + e,
                                               c.blue() / 3 + e);
          continue;
        }
        out = levelOfLuma((grays[i] + k_grayLuma[edgeLevel]) / 3);
      }
      row[x - stage.x()] = k_grays[out];
    }
  }
}

KDRect Controller::GlassView::dockFrame() const {
  return KDRect(8, bounds().height() - 64, 304, 44);
}

KDRect Controller::GlassView::rowFrame(int position) const {
  return KDRect(0, top() + (position - m_firstRow) * k_rowHeight, 310,
                k_rowHeight);
}

void Controller::GlassView::selectionDidChange(int previous, int current) {
  m_amplitude = 0;
  if (Glass::CurrentLayout() == Glass::Layout::Vitrine) {
    if (m_gliding) {
      return;  // the glide draws it, step by step
    }
    // The hero, its neighbors, the dock and its scrubber
    markRectAsDirty(KDRect(0, top(), bounds().width(),
                           bounds().height() - top()));
    return;
  }
  int first = std::clamp(m_firstRow, std::max(0, current - k_listRows + 1),
                         current);
  if (first != m_firstRow) {
    m_firstRow = first;
    markRectAsDirty(
        KDRect(0, top(), bounds().width(), bounds().height() - top()));
  } else {
    markRectAsDirty(rowFrame(previous));
    markRectAsDirty(rowFrame(current));
  }
  markRectAsDirty(KDRect(0, 0, bounds().width(), top()));  // the counter
}

void Controller::GlassView::drawIcon(KDContext* ctx, int position, KDPoint p,
                                     KDColor surface, bool half) const {
  m_controller->setIconAtPosition(position, &m_icon, &m_image);
  KDColor* pixels = App::app()->wallpaperState().cellPixels;
  KDRect icon(p, k_iconWidth, k_iconHeight);
  auto draw = [&](KDColor* buffer, KDColor background) {
    CellContext cell(buffer, ctx->origin(), icon);
    cell.fillRect(icon, background);
    cell.setOrigin(p.translatedBy(ctx->origin()));
    DrawRoundedIcon(&cell, KDRect(KDPointZero, icon.size()),
                    m_icon.currentImage() == &m_image, [&] {
      m_icon.drawRect(&cell, KDRect(KDPointZero, icon.size()));
    });
  };
  bool game = m_icon.currentImage() == &m_image;  // sent in its own colors
  if (!half) {
    draw(pixels, surface);
    ctx->fillRectWithPixels(icon, pixels, nullptr, game);
    return;
  }
  constexpr int n = k_iconWidth * k_iconHeight;
  static_assert(2 * n <= Wallpaper::State::k_cellWidth *
                             Wallpaper::State::k_cellHeight);
  draw(pixels, KDColor::RGB24(0x000000));
  draw(pixels + n, KDColor::RGB24(0xFFFFFF));
  /* Over black the icon gives c * a, over white c * a + 255 (1 - a): what the
   * glass g adds through it is g (1 - a). Each 2 x 2 block makes a pixel. */
  constexpr int w = k_iconWidth / 2, h = k_iconHeight / 2;
  KDColor out[w * h];
  KDPoint absolute = p.translatedBy(ctx->origin());
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int sum[2][3] = {};
      for (int k = 0; k < 2; k++) {
        for (int dy = 0; dy < 2; dy++) {
          for (int dx = 0; dx < 2; dx++) {
            KDColor c = pixels[k * n + (2 * y + dy) * k_iconWidth + 2 * x + dx];
            sum[k][0] += c.red();
            sum[k][1] += c.green();
            sum[k][2] += c.blue();
          }
        }
      }
      KDColor g = KDGlass::Pixel(surface, absolute.x() + x, absolute.y() + y);
      int glass[3] = {g.red(), g.green(), g.blue()};
      int c[3];
      for (int i = 0; i < 3; i++) {
        int black = sum[0][i] / 4, white = sum[1][i] / 4;
        c[i] = std::clamp(black + glass[i] * (white - black) / 255, 0, 255);
      }
      out[y * w + x] = KDColor::RGB888(c[0], c[1], c[2]);
    }
  }
  ctx->fillRectWithPixels(KDRect(p, w, h), out, nullptr, game);
}

void Controller::GlassView::drawBattery(KDContext* ctx, KDPoint p, KDColor ink,
                                        KDColor background) const {
  constexpr KDCoordinate length = 13, thickness = 8;
  KDRect body(p, length, thickness);
  ctx->strokeRect(body, ink);
  ctx->fillRect(KDRect(body.right() + 1, p.y() + 2, 2, thickness - 4), ink);
  int charge = static_cast<int>(Ion::Battery::level());
  KDCoordinate fill =
      (length - 4) * charge / (Ion::Battery::numberOfChargeStates - 1);
  ctx->fillRect(KDRect(p.x() + 2, p.y() + 2, fill, thickness - 4),
                Ion::Battery::isCharging()
                    ? Glass::Gray(Glass::Tokens().accent)
                    : ink);
}

void Controller::GlassView::drawBar(KDContext* ctx) const {
  const GlassTokens& t = Glass::Tokens();
  KDCoordinate w = bounds().width(), h = top();
  const char* title = I18n::translate(I18n::Message::AppsCapital);
  KDFont::Size font = KDFont::Size::Small;
  if (Glass::CurrentLayout() == Glass::Layout::Vitrine) {
    // As the bar of the apps in Vitrine: a pill floating on the wallpaper
    KDColor wall = Glass::Surface(S::Wall);
    ctx->fillRect(KDRect(0, 0, w, h), wall);
    KDCoordinate tw = KDFont::Font(font)->stringSize(title).width() + 16;
    KDRect pill((w - tw) / 2, 1, tw, h - 4);
    Glass::DrawPane(ctx, pill, S::Raised, wall,
                    Glass::Highlight | Glass::Drop, true);
    ctx->alignAndDrawString(
        title, pill.origin(), pill.size(),
        {.style = {.glyphColor = Glass::Gray(t.strong),
                   .backgroundColor = Glass::Surface(S::Raised),
                   .font = font},
         .horizontalAlignment = KDGlyph::k_alignCenter});
    drawBattery(ctx, KDPoint(w - 23, (h - 8) / 2), Glass::Gray(t.text), wall);
    m_controller->drawStatus(ctx, KDPoint(8, 2), Glass::Gray(t.text), wall);
    return;
  }
  // Atlas: the frosted band, the title on the left, where we are on the right
  KDColor chrome = Glass::Surface(S::Chrome);
  ctx->fillRect(KDRect(0, 0, w, h - 1), chrome);
  ctx->fillRect(KDRect(0, h - 1, w, 1), Glass::Gray(t.edgeLo));
  ctx->drawString(title, KDPoint(8, 2),
                  {.glyphColor = Glass::Gray(t.chromeText),
                   .backgroundColor = chrome,
                   .font = font});
  char counter[12];
  Poincare::Print::CustomPrintf(counter, sizeof(counter), "%i/%i", selected() + 1,
                                count());
  KDSize size = KDFont::Font(font)->stringSize(counter);
  KDSize status = KDFont::Font(font)->stringSize(
      AppsContainer::sharedAppsContainer()->statusText());
  m_controller->drawStatus(
      ctx, KDPoint(w - 31 - size.width() - 10 - status.width(), 2),
      Glass::Gray(t.chromeSecondary), chrome);
  ctx->drawString(counter, KDPoint(w - 31 - size.width(), 2),
                  {.glyphColor = Glass::Gray(t.chromeSecondary),
                   .backgroundColor = chrome,
                   .font = font});
  drawBattery(ctx, KDPoint(w - 23, (h - 8) / 2), Glass::Gray(t.chromeText),
              chrome);
}

KDRect Controller::GlassView::bandFrame() const {
  KDRect stage = stageFrame();
  return KDRect(0, stage.y(), bounds().width(), stage.height());
}

/* Where an app of the band stands, [r] places from the middle: at 0 the
 * floating app (full size, its shadow wide), at 1 a neighbor (half size,
 * lower, its shadow small), farther on the same line. In between, everything
 * is interpolated: an app glides from one place to the next. At 0 and 1 the
 * numbers are those of drawStage and of the neighbors as Home always drew
 * them. */
static int nearest(float v) { return static_cast<int>(std::floor(v + .5f)); }

struct BandPlace {
  float scale, left, top;  // the icon: its size and its top left corner
  float shadowX, shadowY, rx, ry;
};

static BandPlace bandPlace(float r, KDCoordinate heroTop) {
  float t = std::min(std::fabs(r), 1.f);
  float spacing = r < 0 ? 122.25f : 122.75f;
  float cx = 160.f + r * spacing;
  float cy = heroTop + 33.f + 25.f * t;
  float s = 1.f - 0.5f * t;
  return {s,
          cx - 27.5f * s,
          cy - 28.f * s,
          cx - 0.75f * t,
          heroTop + 78.f + 3.f * t,
          23.4375f + (12.f - 23.4375f) * t,
          5.225f + (2.f - 5.225f) * t};
}

void Controller::GlassView::drawBandApp(KDContext* ctx, int position, float r,
                                        KDRect rect) const {
  KDCoordinate left = rect.left(), right = rect.right() + 1;
  BandPlace p = bandPlace(r, heroFrame().y());
  const uint8_t* icon = fullIcon(ctx, position)->pixels;
  KDColor dim = Glass::Surface(S::Dim);
  KDPoint o = ctx->origin();
  // Shrunk to half or so, each pixel is the mean of a 2 x 2 block
  int k = p.scale < 0.75f ? 2 : 1;
  /* What only depends on the column is worked out once for the run: the
   * icon's column there (-1 beside it), and whether the shadow reaches it */
  int16_t column[Ion::Display::Width];
  bool shaded[Ion::Display::Width];
  assert(right - left <= Ion::Display::Width);
  for (int x = left; x < right; x++) {
    shaded[x - left] = std::fabs(x + .5f - p.shadowX) < p.rx;
    int u = -1;
    if (!(x + .5f < p.left || x + .5f - p.left >= k_iconWidth * p.scale)) {
      u = static_cast<int>(
          std::floor((x + .5f - p.left) / p.scale - (k - 1) * .5f));
      if (u < 0 || u + k > k_iconWidth) {
        u = -1;
      }
    }
    column[x - left] = u;
  }
  RowBlock rows(ctx, left, rect.top(), right - left);
  for (int y = rect.top(); y <= rect.bottom(); y++) {
    int Y = o.y() + y;
    KDColor* row = rows.next();
    int v = static_cast<int>(
        std::floor((y + .5f - p.top) / p.scale - (k - 1) * .5f));
    bool rowIn = v >= 0 && v + k <= k_iconHeight;
    bool rowShaded = std::fabs(y - p.shadowY) < p.ry;
    const uint8_t* bayer = k_bayer[Y & 3];
    const uint8_t* line = icon + v * k_iconWidth;
    for (int x = left; x < right; x++) {
      int X = o.x() + x;
      bool dark = rowShaded && shaded[x - left] &&
                  shadowDensity(x + .5f - p.shadowX, y - p.shadowY, p.rx,
                                p.ry) > bayer[X & 3];
      int back = dark ? KDGlass::Level(KDGlass::Pixel(dim, X, Y))
                      : m_bandWall.level(X, Y);
      int u = column[x - left];
      if (!rowIn || u < 0) {
        row[x - left] = k_grays[back];  // beside the icon
        continue;
      }
      /* Over black the icon gives its gray, and lets [see] / 15 of what is
       * under through: in 255ths of a level, summed over the block */
      int gray = 0, see = 0;
      for (int j = 0; j < k; j++) {
        for (int i = 0; i < k; i++) {
          int q = line[j * k_iconWidth + u + i];
          gray += q >> 4;
          see += q & 15;
        }
      }
      int n = k * k;
      // Rounded each, the gray and the see-through can sum past white
      row[x - left] = k_grays[std::min(
          15, (gray * 255 + k_grayLuma[back] * see + n * 255 / 2) /
                  (n * 255))];
    }
  }
}

void Controller::GlassView::drawBand(KDContext* ctx, float carousel) const {
  KDRect band = bandFrame();
  m_bandWall.prepare(Glass::Surface(S::Wall),
                     band.origin().translatedBy(ctx->origin()));
  KDCoordinate w = band.width();
  KDCoordinate heroTop = heroFrame().y();
  KDRect stage = stageFrame();
  int n = count();
  /* What each app covers now: its columns are its own, the wallpaper fills
   * those between. Gliding, only the rows an app covers now or covered in the
   * last frame are sent again; the rest of the band has not changed. */
  constexpr int k_none = -1;
  int16_t owner[Ion::Display::Width], top[Ion::Display::Width],
      bottom[Ion::Display::Width];
  assert(w == Ion::Display::Width);
  bool partly = m_gliding && m_bandBoxCount >= 0;
  for (int x = 0; x < w; x++) {
    owner[x] = k_none;
    top[x] = partly ? band.bottom() + 1 : band.top();
    bottom[x] = partly ? band.top() - 1 : band.bottom();
  }
  auto cover = [&](KDRect box) {
    for (int x = std::max<int>(0, box.left()); x <= std::min<int>(w - 1, box.right()); x++) {
      top[x] = std::min<int>(top[x], std::max(box.top(), band.top()));
      bottom[x] = std::max<int>(bottom[x], std::min(box.bottom(), band.bottom()));
    }
  };
  for (int i = 0; i < m_bandBoxCount; i++) {
    const Box& b = m_bandBoxes[i];
    cover(KDRect(b.x, b.y, b.width, b.height));
  }
  m_bandBoxCount = 0;
  int stillPosition = k_none;
  KDCoordinate done = 0;
  int last = std::min(n - 1, static_cast<int>(std::ceil(carousel)) + 2);
  for (int position = std::max(0, static_cast<int>(carousel) - 2);
       position <= last; position++) {
    float r = position - carousel;
    // The selected app at rest floats in its pose (drawStage)
    bool still = r == 0.f && position == selected();
    KDRect box = stage;
    if (!still) {
      BandPlace p = bandPlace(r, heroTop);
      KDCoordinate left = static_cast<KDCoordinate>(std::floor(
                              std::min(p.left, p.shadowX - p.rx))) - 1;
      KDCoordinate right = static_cast<KDCoordinate>(std::ceil(std::max(
                               p.left + k_iconWidth * p.scale,
                               p.shadowX + p.rx))) + 1;
      KDCoordinate up = static_cast<KDCoordinate>(
                            std::floor(std::min(p.top, p.shadowY - p.ry))) - 1;
      KDCoordinate down = static_cast<KDCoordinate>(std::ceil(std::max(
                              p.top + k_iconHeight * p.scale,
                              p.shadowY + p.ry))) + 1;
      box = KDRect(left, up, right - left, down - up + 1);
    }
    KDCoordinate left = std::max<KDCoordinate>(box.left(), done);
    KDCoordinate right = std::min<KDCoordinate>(box.right() + 1, w);
    if (right <= left) {
      continue;
    }
    box = KDRect(left, box.top(), right - left, box.height());
    cover(box);
    m_bandBoxes[m_bandBoxCount++] = {box.x(), box.y(), box.width(),
                                     box.height()};
    for (int x = left; x < right; x++) {
      owner[x] = position;
    }
    if (still) {
      stillPosition = position;
      for (int x = left; x < right; x++) {
        top[x] = band.top();  // the stage is drawn whole
        bottom[x] = band.bottom();
      }
    }
    done = right;
  }
  // Left to right, runs of columns with the same owner and the same rows
  for (int x = 0; x < w;) {
    int end = x + 1;
    while (end < w && owner[end] == owner[x] && top[end] == top[x] &&
           bottom[end] == bottom[x]) {
      end++;
    }
    KDRect run(x, top[x], end - x, bottom[x] - top[x] + 1);
    if (run.height() > 0) {
      if (owner[x] == k_none) {
        fillWall(ctx, run);
      } else if (owner[x] == stillPosition) {
        drawStage(ctx);
      } else {
        drawBandApp(ctx, owner[x], owner[x] - carousel, run);
      }
    }
    x = end;
  }
}

void Controller::GlassView::drawName(KDContext* ctx) const {
  const GlassTokens& t = Glass::Tokens();
  KDColor wall = Glass::Surface(S::Wall);
  KDRect hero = heroFrame();
  int sel = selected();
  KDRect name(hero.x() + 6, stageFrame().bottom() + 2, hero.width() - 12, 20);
  KDRect clip = ctx->clippingRect();
  ctx->setClippingRect(clip.intersectedWith(name.translatedBy(ctx->origin())));
  const char* text = m_controller->nameAtPosition(sel);
  KDFont::Size font =
      KDFont::Font(KDFont::Size::Large)->stringSize(text).width() <=
              name.width()
          ? KDFont::Size::Large
          : KDFont::Size::Small;
  ctx->alignAndDrawString(text, name.origin(), name.size(),
                          {.style = {.glyphColor = Glass::Gray(t.strong),
                                     .backgroundColor = wall,
                                     .font = font},
                           .horizontalAlignment = KDGlyph::k_alignCenter,
                           .verticalAlignment = KDGlyph::k_alignCenter});
  ctx->setClippingRect(clip);
  char where[12];
  Poincare::Print::CustomPrintf(where, sizeof(where), "%i / %i", sel + 1,
                                count());
  // On the bare wallpaper: the text gray, the small font sets it apart
  ctx->alignAndDrawString(where, KDPoint(hero.x(), name.bottom() + 2),
                          KDSize(hero.width(), 16),
                          {.style = {.glyphColor = Glass::Gray(t.text),
                                     .backgroundColor = wall,
                                     .font = KDFont::Size::Small},
                           .horizontalAlignment = KDGlyph::k_alignCenter});
}

void Controller::GlassView::drawDock(KDContext* ctx, float first,
                                     float highlight) const {
  const GlassTokens& t = Glass::Tokens();
  KDRect dock = dockFrame();
  KDColor panel = Glass::Surface(S::Panel);
  int n = count();
  int slots = std::min(k_dockSlots, n);
  KDCoordinate x0 = dock.x() + (dock.width() - slots * k_slotWidth) / 2;
  KDCoordinate end = x0 + slots * k_slotWidth;
  // The strip of slots, moved left by [shift]; the raised slot at [raised]
  int shift = nearest(first * k_slotWidth);
  KDCoordinate raised =
      x0 + nearest(highlight * k_slotWidth) - shift;
  KDRect pane(raised, dock.y() + 3, k_slotWidth, 36);
  KDPoint o = ctx->origin();
  m_dockGlass.prepare(panel, KDPoint(dock.x(), dock.y() + 3).translatedBy(o));
  m_dockRaised.prepare(Glass::Surface(S::Raised),
                       KDPoint(dock.x(), dock.y() + 5).translatedBy(o));
  /* Gliding with the dock still: only the slots the raised pane leaves or
   * reaches change */
  KDCoordinate from = 0, to = Ion::Display::Width;
  if (m_gliding && first == m_dockFirst) {
    KDCoordinate before = x0 + nearest(m_dockHighlight * k_slotWidth) - shift;
    from = std::min(raised, before);
    to = std::max(raised, before) + k_slotWidth;
  }
  m_dockFirst = first;
  m_dockHighlight = highlight;
  KDColor* buffer = scratchFree();
  static_assert(k_slotWidth * 36 <= k_scratchFree);
  /* Each slot is composed in RAM, then sent: its glass, the raised pane where
   * it passes, the accent under it, the icon at half its size over that */
  for (int position = std::max(0, static_cast<int>(first) - 1);
       position < std::min(n, static_cast<int>(first) + slots + 2);
       position++) {
    KDCoordinate x = x0 + position * k_slotWidth - shift;
    KDRect slot = KDRect(x, dock.y() + 3, k_slotWidth, 36)
                      .intersectedWith(KDRect(x0, dock.y(), end - x0, 44));
    if (slot.isEmpty() || slot.right() < from || slot.x() >= to) {
      continue;
    }
    // First, as decoding it uses the scratch buffer
    const HalfIcon* icon = halfIcon(ctx, position);
    /* A game in its colors, at half size: each pixel the mean of a 2 x 2
     * block, weighted by how opaque each is. Worked out before the slot is
     * composed, as the colors lie in the scratch buffer too. */
    constexpr int halves = k_halfWidth * k_halfHeight;
    KDColor gameColors[halves];
    uint8_t gameAlpha[halves];
    const uint8_t* alpha;
    const KDColor* colors = iconColors(position, &alpha);
    for (int y = 0; colors && y < k_halfHeight; y++) {
      for (int x = 0; x < k_halfWidth; x++) {
        int sum[3] = {}, opacity = 0;
        for (int d = 0; d < 4; d++) {
          int i = (2 * y + (d >> 1)) * k_iconWidth + 2 * x + (d & 1);
          sum[0] += colors[i].red() * alpha[i];
          sum[1] += colors[i].green() * alpha[i];
          sum[2] += colors[i].blue() * alpha[i];
          opacity += alpha[i];
        }
        int k = std::max(1, opacity);
        gameColors[y * k_halfWidth + x] =
            KDColor::RGB888(sum[0] / k, sum[1] / k, sum[2] / k);
        gameAlpha[y * k_halfWidth + x] = opacity / 4;
      }
    }
    CellContext cell(buffer, o, slot);
    {
      KDColor* out = buffer;
      for (int y = 0; y < slot.height(); y++) {
        int i = m_dockGlass.index(o.x() + slot.x(), o.y() + slot.y() + y);
        for (int x = 0; x < slot.width(); x++, i++) {
          *out++ = k_grays[m_dockGlass.levels[i >> 1] >> (i & 1) * 4 & 15];
        }
      }
    }
    if (!pane.intersectedWith(slot).isEmpty()) {
      // Ringed with the accent, so that it shows on every wallpaper
      Glass::FillRoundedRect(&cell, pane, Glass::Gray(t.accent), true);
      KDRect inner(pane.x() + 2, pane.y() + 2, pane.width() - 4,
                   pane.height() - 4);
      if (KDRect(dock.x(), dock.y() + 5, 304, 32).intersectedWith(inner) ==
          inner) {
        drawRaised(&cell, buffer, slot, inner);
      } else {
        Glass::DrawPane(&cell, inner, S::Raised, panel, Glass::Highlight,
                        true);
      }
      cell.fillRect(KDRect(raised + (k_slotWidth - 14) / 2, dock.y() + 35, 14, 2),
                    Glass::Gray(t.accent));
    }
    // The icon at half its size, over what the slot holds there
    if (!colors) {
      KDPoint p(x + 3, dock.y() + 7);
      for (int y = 0; y < k_halfHeight; y++) {
        int by = p.y() + y - slot.y();
        for (int i = 0; i < k_halfWidth; i++) {
          int bx = p.x() + i - slot.x();
          if (bx < 0 || bx >= slot.width()) {
            continue;
          }
          uint8_t q = icon->pixels[y * k_halfWidth + i];
          KDColor& g = buffer[by * slot.width() + bx];
          g = k_grays[std::min(15, ((q >> 4) * 255 + luma(g) * (q & 15) + 127) /
                                       255)];
        }
      }
    }
    /* The pane's rounded corners blend: the only colors not among the 16
     * grays, brought to them here */
    KDRect lit = pane.intersectedWith(slot);
    for (int y = lit.top(); y <= lit.bottom(); y++) {
      KDColor* p = buffer + (y - slot.y()) * slot.width() + lit.x() - slot.x();
      for (int x = 0; x < lit.width(); x++) {
        p[x] = KDGlass::Quantize(p[x]);
      }
    }
    // A game's colors go over the grays, not brought to them
    for (int y = 0; colors && y < k_halfHeight; y++) {
      int by = dock.y() + 7 + y - slot.y();
      for (int i = 0; i < k_halfWidth; i++) {
        int bx = x + 3 + i - slot.x();
        if (bx < 0 || bx >= slot.width()) {
          continue;
        }
        KDColor& g = buffer[by * slot.width() + bx];
        g = KDColor::Blend(gameColors[y * k_halfWidth + i], g,
                           gameAlpha[y * k_halfWidth + i]);
      }
    }
    pushGrays(ctx, slot, buffer);
  }
}

/* As Glass::DrawPane(S::Raised, Highlight, small) draws it: its body from the
 * levels, its corners and its top line as there */
void Controller::GlassView::drawRaised(KDContext* cell, KDColor* buffer,
                                       KDRect slot, KDRect inner) const {
  constexpr KDCoordinate R = 5;
  KDPoint o = cell->origin();
  KDRect bodies[] = {
      KDRect(inner.x() + R, inner.y(), inner.width() - 2 * R, inner.height()),
      KDRect(inner.x(), inner.y() + R, R, inner.height() - 2 * R),
      KDRect(inner.right() - R + 1, inner.y() + R, R, inner.height() - 2 * R)};
  for (KDRect body : bodies) {
    KDRect r = body.intersectedWith(slot);
    for (int y = r.top(); y <= r.bottom(); y++) {
      KDColor* p = buffer + (y - slot.y()) * slot.width() + r.x() - slot.x();
      int i = m_dockRaised.index(o.x() + r.x(), o.y() + y);
      for (int x = 0; x < r.width(); x++, i++) {
        p[x] = k_grays[m_dockRaised.levels[i >> 1] >> (i & 1) * 4 & 15];
      }
    }
  }
  constexpr static KDMask<R> corner = KDMakeRoundedCorner<R>();
  KDColor raised = Glass::Surface(S::Raised);
  for (int c = 0; c < 4; c++) {
    bool right = c & 1, bottom = c & 2;
    uint8_t mask[R * R];
    KDColor work[R * R];
    for (int j = 0; j < R; j++) {
      for (int i = 0; i < R; i++) {
        mask[j * R + i] =
            corner.m_mask[bottom ? R - 1 - j : j][right ? R - 1 - i : i];
      }
    }
    cell->blendRectWithMask(
        KDRect(right ? inner.right() - R + 1 : inner.x(),
               bottom ? inner.bottom() - R + 1 : inner.y(), R, R),
        raised, mask, work);
  }
  cell->fillRect(KDRect(inner.x() + R, inner.y(), inner.width() - 2 * R, 1),
                 Glass::Gray(Glass::Tokens().edgeHi));
}

void Controller::GlassView::drawScrubber(KDContext* ctx, float first) const {
  int n = count();
  if (n <= k_dockSlots) {
    return;
  }
  // Where the dock is among all the apps: the well, the thumb, the well
  KDRect track(60, dockFrame().bottom() + 8, 200, 3);
  KDColor well = Glass::Surface(S::Well);
  KDCoordinate length =
      std::max<KDCoordinate>(12, track.width() * k_dockSlots / n);
  KDCoordinate x = track.x() + nearest((track.width() - length) * first /
                                       std::max(1, n - k_dockSlots));
  ctx->fillRect(KDRect(track.x(), track.y(), x - track.x(), 3), well);
  ctx->fillRect(KDRect(x, track.y(), length, 3),
                Glass::Gray(Glass::Tokens().accent));
  ctx->fillRect(KDRect(x + length, track.y(), track.right() + 1 - x - length, 3),
                well);
}

void Controller::GlassView::prepareGlide() {
  if (m_gliding) {
    return;  // a glide not played yet: it still starts where it stood
  }
  int sel = selected();
  m_from[0] = sel;
  m_from[1] = dockStart();
  m_from[2] = sel;
  m_gliding = true;
  m_nameDirty = true;
}

void Controller::GlassView::setGlide(float progress) {
  int sel = selected();
  float to[3] = {static_cast<float>(sel), static_cast<float>(dockStart()),
                 static_cast<float>(sel)};
  for (int i = 0; i < 3; i++) {
    // The last step lands exactly: it is the still picture
    m_now[i] = progress >= 1.f ? to[i] : m_from[i] + (to[i] - m_from[i]) * progress;
  }
  KDRect dock = dockFrame();
  markRectAsDirty(bandFrame());
  markRectAsDirty(KDRect(0, dock.y(), bounds().width(), 16 + dock.height()));
}

void Controller::GlassView::drawVitrine(KDContext* ctx, KDRect rect) const {
  const GlassTokens& t = Glass::Tokens();
  KDColor wall = Glass::Surface(S::Wall);
  int sel = selected();
  KDCoordinate w = bounds().width(), h = bounds().height();
  KDRect band = bandFrame();
  KDRect stage = stageFrame();
  KDRect dock = dockFrame();
  float carousel = m_gliding ? m_now[0] : sel;
  float first = m_gliding ? m_now[1] : dockStart();
  float highlight = m_gliding ? m_now[2] : sel;
  /* Still: everything. Gliding: only what moves, each pixel sent once, and
   * the name once */
  if (!m_gliding) {
    ctx->fillRect(KDRect(0, top(), w, band.y() - top()), wall);
    ctx->fillRect(KDRect(0, band.bottom() + 1, w, h - band.bottom() - 1), wall);
  }
  if (!rect.intersectedWith(band).isEmpty()) {
    drawBand(ctx, carousel);
  }
  if (!m_gliding && m_controller->m_moving) {
    // Being moved: lifted, and arrows on both sides
    KDColor accent = Glass::Gray(t.accent);
    KDCoordinate cy = stage.y() + 30;
    for (int i = 0; i < 5; i++) {
      ctx->fillRect(KDRect(stage.x() - 10 + i, cy - i, 1, 2 * i + 1), accent);
      ctx->fillRect(KDRect(stage.right() + 10 - i, cy - i, 1, 2 * i + 1),
                    accent);
    }
  }
  if (!m_gliding || m_nameDirty) {
    if (m_gliding) {
      ctx->fillRect(KDRect(0, band.bottom() + 1, w, dock.y() - band.bottom() - 1),
                    wall);
    }
    drawName(ctx);
    m_nameDirty = false;
  }
  if (!m_gliding) {
    Glass::DrawPane(ctx, dock, S::Panel, wall);
  }
  {
    drawDock(ctx, first, highlight);
    drawScrubber(ctx, first);
  }
}

void Controller::GlassView::drawAtlas(KDContext* ctx, KDRect rect) const {
  const GlassTokens& t = Glass::Tokens();
  KDColor panel = Glass::Surface(S::Panel);
  KDColor raised = Glass::Surface(S::Raised);
  int n = count(), sel = selected();
  KDCoordinate bottom = bounds().height();
  // The sheet, and the rail on its side
  ctx->fillRect(KDRect(310, top(), 10, bottom - top()), panel);
  KDRect rail(314, top() + 4, 3, bottom - top() - 8);
  ctx->fillRect(rail, Glass::Surface(S::Well));
  if (n > k_listRows) {
    KDCoordinate length = rail.height() * k_listRows / n;
    KDCoordinate y = rail.y() + (rail.height() - length) * m_firstRow /
                                    (n - k_listRows);
    ctx->fillRect(KDRect(rail.x(), y, 3, length), Glass::Gray(t.accent));
  }
  int settings = m_controller->positionOfAppIndex(
      AppsContainer::sharedAppsContainer()->numberOfBuiltinApps() - 1);
  for (int position = m_firstRow;
       position < std::min(n, m_firstRow + k_listRows + 1); position++) {
    KDRect row = rowFrame(position);
    if (row.intersectedWith(rect).isEmpty()) {
      continue;
    }
    bool isSelected = position == sel;
    KDColor surface = isSelected ? raised : panel;
    ctx->fillRect(row, surface);
    ctx->fillRect(KDRect(48, row.bottom(), row.width() - 48, 1),
                  Glass::Gray(t.line));
    if (isSelected) {
      ctx->fillRect(KDRect(0, row.y() + 6, 3, row.height() - 12),
                    Glass::Gray(m_controller->m_moving ? t.strong : t.accent));
    }
    drawIcon(ctx, position, KDPoint(12, row.y() + 4), surface, true);
    KDRect clip = ctx->clippingRect();
    ctx->setClippingRect(clip.intersectedWith(
        KDRect(48, row.y(), 224, row.height()).translatedBy(ctx->origin())));
    ctx->drawString(m_controller->nameAtPosition(position),
                    KDPoint(50, row.y() + 9),
                    {.glyphColor = Glass::Gray(isSelected ? t.strong : t.text),
                     .backgroundColor = surface,
                     .font = KDFont::Size::Large});
    ctx->setClippingRect(clip);
    // The key that opens it from here
    char key = position < 9 ? '1' + position : position == settings ? '0' : 0;
    if (key) {
      KDRect cap(282, row.y() + 9, 18, 18);
      Glass::DrawPane(ctx, cap, S::Well, surface,
                      Glass::Shadow | Glass::Highlight, true);
      char text[2] = {key, 0};
      ctx->alignAndDrawString(
          text, cap.origin(), cap.size(),
          {.style = {.glyphColor = Glass::Gray(t.secondary),
                     .backgroundColor = Glass::Surface(S::Well),
                     .font = KDFont::Size::Small},
           .horizontalAlignment = KDGlyph::k_alignCenter,
           .verticalAlignment = KDGlyph::k_alignCenter});
    }
  }
  // Below the last app, the sheet goes on
  KDCoordinate end = rowFrame(n).y();
  if (end < bottom) {
    ctx->fillRect(KDRect(0, end, 310, bottom - end), panel);
  }
}

void Controller::GlassView::drawRect(KDContext* ctx, KDRect rect) const {
  if (top() > 0 && rect.y() < top()) {
    drawBar(ctx);
  }
  if (rect.bottom() < top()) {
    return;
  }
  if (Glass::CurrentLayout() == Glass::Layout::Vitrine) {
    if (stageFrame().containsRect(rect)) {
      drawStage(ctx);  // a frame of the floating icon
    } else {
      drawVitrine(ctx, rect);
    }
  } else {
    drawAtlas(ctx, rect);
  }
}

}  // namespace Home
