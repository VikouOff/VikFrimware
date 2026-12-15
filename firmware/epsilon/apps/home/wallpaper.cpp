#include "wallpaper.h"

#include <apps/exam_mode_manager.h>
#include <apps/home/prepared_builtin_wallpaper.h>
#include <ion/external_apps.h>
#include <omg/utf8_decoder.h>
#include <string.h>

#include <algorithm>

#include "app.h"

#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>
#endif

namespace Home {
namespace Wallpaper {

constexpr static int k_width = Ion::Display::Width;
constexpr static int k_height = Ion::Display::Height;
constexpr static uint32_t k_pixelsSize = k_width * k_height * sizeof(KDColor);

static State& state() { return App::app()->wallpaperState(); }

static bool inApps(uintptr_t address) {
  return Ion::ExternalApps::addressWithinExternalAppsSection(
      reinterpret_cast<const uint8_t*>(address));
}

static bool picturesOf(Ion::ExternalApps::App app) {
  // Nothing of the app is trusted: what is read must be in its flash.
  const char* name = app.name();
  if (name == nullptr) {
    return false;
  }
  uintptr_t header = (reinterpret_cast<uintptr_t>(name) + strlen(name) + 4) &
                     ~static_cast<uintptr_t>(3);
  if (!inApps(header) || !inApps(header + k_headerSize - 1)) {
    return false;
  }
  const uint8_t* h = reinterpret_cast<const uint8_t*>(header);
  if (memcmp(h, k_magic, sizeof(k_magic) - 1) != 0) {
    return false;
  }
  uint16_t size[2];
  uint32_t pictures[2];
  memcpy(size, h + 8, sizeof(size));
  memcpy(pictures, h + 12, sizeof(pictures));
  if (size[0] != k_width || size[1] != k_height) {
    return false;
  }
  for (uint32_t pixels : pictures) {
    if (pixels % 2 != 0 || !inApps(pixels) ||
        !inApps(pixels + k_pixelsSize - 1)) {
      return false;
    }
  }
  state().pixels = reinterpret_cast<const KDColor*>(pictures[0]);
  state().blurredPixels = reinterpret_cast<const KDColor*>(pictures[1]);
  return true;
}

void Refresh() {
  state().pixels = nullptr;
  state().blurredPixels = nullptr;
#if !PLATFORM_DEVICE
  /* The simulator has no external apps: a file holding the header then the
   * two pictures stands for the app. For screenshots only. */
  static KDColor s_simulatorPixels[2][k_width * k_height];
  const char* path = getenv("VIK_WALLPAPER");
  if (FILE* f = path ? fopen(path, "rb") : nullptr) {
    fseek(f, k_headerSize, SEEK_SET);
    if (fread(s_simulatorPixels, 1, 2 * k_pixelsSize, f) == 2 * k_pixelsSize) {
      state().pixels = s_simulatorPixels[0];
      state().blurredPixels = s_simulatorPixels[1];
    }
    fclose(f);
    return;
  }
#endif
  for (Ion::ExternalApps::App app :
       Ion::ExternalApps::Apps(ExamModeManager::ExamMode().isActive())) {
    if (picturesOf(app)) {
      return;
    }
  }
}

// Without a wallpaper app, the one the firmware comes with
bool Exists() { return true; }
void SetHidden(bool hidden) { state().hidden = hidden; }
void SetBlurred(bool blurred) { state().blurred = blurred; }
bool Shown() { return !state().hidden; }

static const KDColor* pictureRow(bool blurred, int first) {
  if (state().pixels != nullptr) {
    return (blurred ? state().blurredPixels : state().pixels) + first;
  }
  /* The exact bilinear scaling and Bayer dithering are done at build time.
   * These read-only pixels live in flash. The soft image is its own blur. */
  static_assert(k_preparedWidth == k_width && k_preparedHeight == k_height);
  static_assert(sizeof(k_preparedPixels) == k_pixelsSize);
  return k_preparedPixels + first;
}

/* Pushes, row by row, the part of [rect] that can be seen, each row made by
 * [makeRow](its first pixel on the screen, its width, its pixels). */
template <typename MakeRow>
static void pushRows(KDContext* ctx, KDRect rect, MakeRow makeRow) {
  KDRect visible = rect.translatedBy(ctx->origin())
                       .intersectedWith(ctx->clippingRect())
                       .intersectedWith(KDRect(0, 0, k_width, k_height));
  KDColor row[k_width];
  for (KDCoordinate y = visible.top(); y <= visible.bottom(); y++) {
    const KDColor* pixels = makeRow(y * k_width + visible.x(), visible.width(),
                                    row);
    ctx->fillRectWithPixels(
        KDRect(visible.x() - ctx->origin().x(), y - ctx->origin().y(),
               visible.width(), 1),
        pixels, nullptr);
  }
}

bool Draw(KDContext* ctx, KDRect rect) {
  if (!Shown()) {
    return false;
  }
  pushRows(ctx, rect, [](int first, int, KDColor*) {
    return pictureRow(state().blurred, first);
  });
  return true;
}

void DrawFrosted(KDContext* ctx, KDRect rect, KDColor tint, uint8_t opacity) {
  if (!Shown()) {
    ctx->fillRect(rect, tint);
    return;
  }
  pushRows(ctx, rect, [tint, opacity](int first, int width, KDColor* row) {
    const KDColor* blurred = pictureRow(true, first);
    for (int x = 0; x < width; x++) {
      row[x] = KDColor::Blend(tint, blurred[x], opacity);
    }
    return row;
  });
}

/* The glyphs of a font hold k_grayscaleBitsPerPixel bits per pixel. */
static uint8_t grayAt(const uint8_t* grayscale, KDFont::Size font, int x,
                      int y) {
  int bits = (y * KDFont::GlyphMaxWidth(font) + x) * k_grayscaleBitsPerPixel;
  // The first pixel of a byte is in its high bits (KDFont::colorizeGlyphBuffer)
  return (grayscale[bits / 8] >> (8 - k_grayscaleBitsPerPixel - bits % 8)) &
         (0xFF >> (8 - k_grayscaleBitsPerPixel));
}

KDSize TextSize(const char* text, KDFont::Size font, Turn turn) {
  KDSize size = KDFont::Font(font)->stringSize(text);
  return turn == Turn::None ? size : KDSize(size.height(), size.width());
}

void DrawText(KDContext* ctx, const char* text, KDPoint origin,
              KDFont::Size font, KDColor color, Turn turn) {
  constexpr int k_maxGray = (1 << k_grayscaleBitsPerPixel) - 1;
  const KDCoordinate w = KDFont::GlyphMaxWidth(KDFont::Size::Large);
  const KDCoordinate h = KDFont::GlyphHeight(KDFont::Size::Large);
  KDCoordinate glyphWidth = KDFont::GlyphMaxWidth(font);
  KDCoordinate glyphHeight = KDFont::GlyphHeight(font);
  // The mask tells how much of what is drawn stays: 255 where no glyph is
  uint8_t mask[w * h];
  KDColor workingBuffer[w * h];
  KDFont::GlyphBuffer glyphBuffer;
  KDCoordinate length = TextSize(text, font).width();
  KDCoordinate advance = 0;
  UTF8Decoder decoder(text);
  CodePoint codePoint = decoder.nextCodePoint();
  while (codePoint != UCodePointNull) {
    if (codePoint.isCombining()) {
      codePoint = decoder.nextCodePoint();
      continue;
    }
    KDFont::Font(font)->setGlyphGrayscalesForCodePoint(codePoint, &glyphBuffer);
    codePoint = decoder.nextCodePoint();
    while (codePoint.isCombining()) {
      KDFont::Font(font)->accumulateGlyphGrayscalesForCodePoint(codePoint,
                                                                &glyphBuffer);
      codePoint = decoder.nextCodePoint();
    }
    const uint8_t* grayscale = glyphBuffer.grayscaleBuffer();
    KDRect glyph = KDRectZero;
    for (int y = 0; y < glyphHeight; y++) {
      for (int x = 0; x < glyphWidth; x++) {
        uint8_t keep = 255 - grayAt(grayscale, font, x, y) * 255 / k_maxGray;
        switch (turn) {
          case Turn::None:
            mask[y * glyphWidth + x] = keep;
            break;
          case Turn::Up:  // a quarter turn counterclockwise
            mask[(glyphWidth - 1 - x) * glyphHeight + y] = keep;
            break;
          case Turn::Down:  // a quarter turn clockwise
            mask[x * glyphHeight + glyphHeight - 1 - y] = keep;
            break;
        }
      }
    }
    switch (turn) {
      case Turn::None:
        glyph = KDRect(origin.x() + advance, origin.y(), glyphWidth,
                       glyphHeight);
        break;
      case Turn::Up:
        glyph = KDRect(origin.x(), origin.y() + length - advance - glyphWidth,
                       glyphHeight, glyphWidth);
        break;
      case Turn::Down:
        glyph = KDRect(origin.x(), origin.y() + advance, glyphHeight,
                       glyphWidth);
        break;
    }
    ctx->blendRectWithMask(glyph, color, mask, workingBuffer);
    advance += glyphWidth;
  }
}

}  // namespace Wallpaper
}  // namespace Home
