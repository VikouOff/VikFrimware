#include <ion/display.h>
#include <ion/src/shared/splash.h>
#include <ion/timing.h>
#include <kandinsky/color.h>
#include <kandinsky/font.h>
#include <kandinsky/rect.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>

namespace Ion {
namespace Splash {

/* The splash is drawn before the preferences are read: its colors are fixed,
 * and are the same on both themes. */
constexpr static KDColor k_background = KDBlack;
constexpr static KDColor k_textColor = KDColor::RGB24(0xE8F2FF);
constexpr static KDColor k_cyan = KDColor::RGB24(0x7ADBE5);
constexpr static KDColor k_violet = KDColor::RGB24(0xAC9EF5);

/* Timings, in milliseconds. The screen stays black up to k_blackEnd, so that
 * the logo of the bootloader visibly yields to the splash. The name then fades
 * in while climbing a little, and a line draws itself under it; a light runs
 * along the line; everything stays, then fades out. */
constexpr static uint32_t k_framePeriod = 25;  // 40 frames per second
constexpr static uint32_t k_blackEnd = 75;
constexpr static uint32_t k_fadeInEnd = 375;
constexpr static uint32_t k_shineEnd = 675;
constexpr static uint32_t k_fadeOutStart = 2575;
constexpr static uint32_t k_duration = 2750;

constexpr static char k_name[] = "Vik Firmware";
constexpr static int k_nameLength = sizeof(k_name) - 1;

/* The large font is drawn twice as large, which makes the name 240 pixels
 * wide. The frame of the name covers the rows the name climbs. The name and
 * the line under it are centered on the screen. */
constexpr static KDFont::Size k_fontSize = KDFont::Size::Large;
constexpr static int k_scale = 2;
constexpr static KDCoordinate k_glyphWidth =
    KDFont::GlyphMaxWidth(k_fontSize) * k_scale;
constexpr static KDCoordinate k_glyphHeight =
    KDFont::GlyphHeight(k_fontSize) * k_scale;
constexpr static KDCoordinate k_nameRise = 6;
constexpr static KDRect k_nameFrame(
    (Ion::Display::Width - k_nameLength * k_glyphWidth) / 2, 98,
    k_nameLength* k_glyphWidth, k_glyphHeight + k_nameRise);

/* The line under the name is a gradient from cyan to violet. It is drawn
 * after the name: the frame of the name reaches below it. The light that runs
 * along the line brightens it over k_shineWidth pixels on each side of its
 * position. */
constexpr static KDCoordinate k_lineWidth = k_nameFrame.width();
constexpr static KDCoordinate k_lineHeight = 2;
constexpr static KDCoordinate k_lineY = k_nameFrame.y() + k_glyphHeight + 2;
constexpr static KDCoordinate k_shineWidth = 48;

/* What is on screen at a given time. */
struct Frame {
  uint8_t brightness;  // 0..255
  uint8_t line;        // drawn part of the line, 0..255
  uint8_t rise;        // pixels the name still has to climb
  int16_t shine;       // position of the light along the line, -1 if none
  bool operator==(const Frame&) const = default;
};

static void (*s_frameCallback)() = nullptr;

/* 255 * (1 - (1 - x)^2): a motion that starts fast and lands softly. */
static uint32_t easeOut(uint32_t x) {
  uint32_t y = 255 - x;
  return 255 - y * y / 255;
}

/* 255 * (3 * x^2 - 2 * x^3): a motion that starts and lands softly. */
static uint32_t smoothStep(uint32_t x) { return x * x * (765 - 2 * x) / 65025; }

static Frame frameAt(uint32_t time) {
  Frame frame = {.brightness = 255, .line = 255, .rise = 0, .shine = -1};
  if (time <= k_fadeInEnd) {
    uint32_t e =
        easeOut((time - k_blackEnd) * 255 / (k_fadeInEnd - k_blackEnd));
    frame.brightness = e;
    frame.line = e;
    frame.rise = k_nameRise * (255 - e) / 255;
  } else if (time <= k_shineEnd) {
    frame.shine =
        smoothStep((time - k_fadeInEnd) * 255 / (k_shineEnd - k_fadeInEnd));
  } else if (time > k_fadeOutStart) {
    frame.brightness =
        255 - (time - k_fadeOutStart) * 255 / (k_duration - k_fadeOutStart);
  }
  return frame;
}

/* The grayscale values of a glyph are packed, k_grayscaleBitsPerPixel bits per
 * pixel. */
static uint8_t grayAt(const uint8_t* grayscale, int x, int y) {
  int bits =
      (y * KDFont::GlyphMaxWidth(k_fontSize) + x) * k_grayscaleBitsPerPixel;
  // The first pixel of a byte is in its high bits (KDFont::colorizeGlyphBuffer)
  return (grayscale[bits / 8] >> (8 - k_grayscaleBitsPerPixel - bits % 8)) &
         (0xFF >> (8 - k_grayscaleBitsPerPixel));
}

/* Draws the glyph twice as large in [block], [rise] pixels below its place in
 * the frame of the name: each pixel of the glyph becomes a square of k_scale
 * pixels of the same shade, which keeps the anti-aliasing of the font. The
 * rows of the frame that fall outside of the glyph are black. */
static void scaleGlyph(const uint8_t* grayscale,
                       const KDFont::RenderPalette* palette, int rise,
                       KDColor* block) {
  for (int j = 0; j < k_nameFrame.height(); j++) {
    int glyphRow = j - rise;
    for (int i = 0; i < k_glyphWidth; i++) {
      *block++ = palette->colorAtIndex(
          0 <= glyphRow && glyphRow < k_glyphHeight
              ? grayAt(grayscale, i / k_scale, glyphRow / k_scale)
              : 0);
    }
  }
}

static void drawName(uint8_t rise, uint8_t brightness) {
  const KDFont* font = KDFont::Font(k_fontSize);
  KDFont::RenderPalette palette = KDFont::Palette(
      KDColor::Blend(k_textColor, k_background, brightness), k_background);
  KDFont::GlyphBuffer glyphBuffer;
  KDColor block[k_glyphWidth * k_nameFrame.height()];
  for (int i = 0; i < k_nameLength; i++) {
    font->setGlyphGrayscalesForCodePoint(CodePoint(k_name[i]), &glyphBuffer);
    scaleGlyph(glyphBuffer.grayscaleBuffer(), &palette, rise, block);
    Ion::Display::pushRect(
        KDRect(k_nameFrame.x() + i * k_glyphWidth, k_nameFrame.y(),
               k_glyphWidth, k_nameFrame.height()),
        block);
  }
}

static void drawLine(const Frame& frame) {
  KDCoordinate width = (frame.line * k_lineWidth / 255) & ~1;
  if (width == 0) {
    return;
  }
  /* The line draws itself from its middle: what is drawn is the matching part
   * of the whole gradient. */
  KDCoordinate left = (k_lineWidth - width) / 2;
  int shine =
      frame.shine * (k_lineWidth + 2 * k_shineWidth) / 255 - k_shineWidth;
  KDColor pixels[k_lineWidth * k_lineHeight];
  for (int i = 0; i < width; i++) {
    int x = i + left;
    KDColor color =
        KDColor::Blend(k_violet, k_cyan, x * 255 / (k_lineWidth - 1));
    int distance = x - shine;
    if (frame.shine >= 0 && distance < k_shineWidth &&
        distance > -k_shineWidth) {
      distance = distance < 0 ? -distance : distance;
      color = KDColor::Blend(k_textColor, color,
                             255 - distance * 255 / k_shineWidth);
    }
    pixels[i] = KDColor::Blend(color, k_background, frame.brightness);
    pixels[width + i] = pixels[i];
  }
  Ion::Display::pushRect(
      KDRect(k_nameFrame.x() + left, k_lineY, width, k_lineHeight), pixels);
}

void setFrameCallback(void (*callback)()) { s_frameCallback = callback; }

void play() {
  static_assert(k_duration % k_framePeriod == 0);
  uint64_t start = Ion::Timing::millis();
  Ion::Display::pushRectUniform(Ion::Display::Rect, k_background);
  Frame previous = {};
  for (uint32_t time = 0;;) {
    if (time > k_blackEnd) {
      Frame frame = frameAt(time);
      /* Only what changed since the previous frame is pushed, and the line
       * last: the blocks of the name reach below it. */
      if (frame != previous) {
        if (frame.brightness != previous.brightness ||
            frame.rise != previous.rise) {
          drawName(frame.rise, frame.brightness);
        }
        drawLine(frame);
      }
      previous = frame;
    }
    if (s_frameCallback != nullptr) {
      s_frameCallback();
    }
    if (time == k_duration) {
      break;
    }
    /* The next frame is due one period later, unless drawing took so long that
     * it is already overdue: the frames in between are skipped. */
    int64_t now = static_cast<int64_t>(Ion::Timing::millis()) - start;
    int64_t next = time + k_framePeriod;
    if (now >= next) {
      next = std::min<int64_t>(
          k_duration,
          (static_cast<uint32_t>(now) / k_framePeriod + 1) * k_framePeriod);
    }
    /* Never sleep more than one period, so that a stopped clock cannot make
     * the splash last longer than k_duration either. */
    int64_t delay = std::min<int64_t>(k_framePeriod, next - now);
    if (delay > 0) {
      Ion::Timing::msleep(static_cast<uint32_t>(delay));
    }
    time = next;
  }
}

}  // namespace Splash
}  // namespace Ion
