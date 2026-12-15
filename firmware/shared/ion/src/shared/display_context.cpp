#include <ion/display.h>
#include <kandinsky/basic_color.h>
#include <kandinsky/glass.h>

#include <assert.h>

#include <algorithm>

namespace Ion::Display {

OMG::GlobalBox<Context> Context::SharedContext;

Context::Context() : KDContext(KDPointZero, Ion::Display::Rect) {}

/* Cooki glass: with a glass theme on, the screen shows its 16 grays only.
 * What is pushed is brought to them here, a chunk of rows at a time. */
#if !PLATFORM_DEVICE
unsigned long g_simPushed = 0, g_simPushes = 0;  // shortcut: test only
// test only: 0 quantized px, 1 grays px, 2 uniform px, 3 glyphs, 4 pane Row px, 5 other Row px
unsigned long g_simCount[8];
unsigned char g_simOverdraw[240][320];  // test only: sends per pixel
static void countOverdraw(KDRect r) {
  for (int y = r.top(); y <= r.bottom(); y++)
    for (int x = r.left(); x <= r.right(); x++)
      if (y >= 0 && y < 240 && x >= 0 && x < 320 && g_simOverdraw[y][x] < 255) g_simOverdraw[y][x]++;
}
#endif
void Context::pushRect(KDRect rect, const KDColor* pixels) {
#if !PLATFORM_DEVICE
  g_simPushed += rect.width() * rect.height();
  g_simPushes++;
  g_simCount[0] += rect.width() * rect.height();
  countOverdraw(rect);
#endif
  if (!KDGlass::Active() || rect.isEmpty()) {
    Ion::Display::pushRect(rect, pixels);
    return;
  }
  // Rows are at most the screen's width: k_chunk holds two of them at least
  constexpr int k_chunk = 2 * Ion::Display::Width;
  KDColor gray[k_chunk];
  int width = rect.width();
  assert(width <= Ion::Display::Width);
  int rows = k_chunk / std::max(1, width);
  // Runs of one color are common: the last one is remembered
  uint16_t last = static_cast<uint16_t>(pixels[0]);
  KDColor lastGray = KDGlass::Quantize(pixels[0]);
  for (KDCoordinate y = 0; y < rect.height(); y += rows) {
    int n = std::min<int>(rows, rect.height() - y);
    const KDColor* from = pixels + y * width;
    for (int i = 0; i < n * width; i++) {
      uint16_t c = static_cast<uint16_t>(from[i]);
      if (c != last) {
        last = c;
        /* Quantize, inlined: the luminance, then the nearest gray. Surfaces
         * are not expected here, but are still told apart. */
        if (KDGlass::IsSurface(from[i])) {
          lastGray = KDGlass::Quantize(from[i]);
        } else {
          int luma =
              ((c >> 11) * 630 + ((c >> 5) & 63) * 608 + (c & 31) * 240) >> 8;
          lastGray = KDGlass::k_grays[(luma * 15 + 127) / 255];
        }
      }
      gray[i] = lastGray;
    }
    Ion::Display::pushRect(KDRect(rect.x(), rect.y() + y, width, n), gray);
  }
}

void Context::pushGrays(KDRect rect, const KDColor* pixels) {
#if !PLATFORM_DEVICE
  g_simPushed += rect.width() * rect.height();
  g_simPushes++;
  g_simCount[1] += rect.width() * rect.height();
  countOverdraw(rect);
#endif
  Ion::Display::pushRect(rect, pixels);
}

void Context::pushRectUniform(KDRect rect, KDColor color) {
#if !PLATFORM_DEVICE
  g_simPushed += rect.width() * rect.height();
  g_simPushes++;
  g_simCount[2] += rect.width() * rect.height();
  countOverdraw(rect);
#endif
  Ion::Display::pushRectUniform(
      rect, KDGlass::Active() ? KDGlass::Quantize(color) : color);
}

void Context::pullRect(KDRect rect, KDColor* pixels) {
  Ion::Display::pullRect(rect, pixels);
}

static KDPoint s_cursor = KDPointZero;

void Context::Putchar(char c) {
  constexpr KDFont::Size font = KDFont::Size::Large;
  constexpr KDGlyph::Style style = {.font = font};
  char text[2] = {c, 0};
  if (s_cursor.x() > Ion::Display::Width - KDFont::GlyphWidth(font, c)) {
    s_cursor = SharedContext->drawString("\n", s_cursor, style);
  }
  if (s_cursor.y() > Ion::Display::Height - 2 * KDFont::GlyphHeight(font)) {
    Clear(KDPoint(s_cursor.x(), 0));
  }
  s_cursor = SharedContext->drawString(text, s_cursor, style);
}

void Context::Clear(KDPoint newCursorPosition) {
  Context* ctx = SharedContext;
  ctx->setOrigin(KDPointZero);
  ctx->setClippingRect(Ion::Display::Rect);
  ctx->pushRectUniform(Ion::Display::Rect, BasicColor::White);
  s_cursor = newCursorPosition;
}

}  // namespace Ion::Display
