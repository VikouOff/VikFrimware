#pragma once

#include <kandinsky/color.h>
#include <stdint.h>

/* Cooki glass: frosted surfaces etched in 16 grays.
 *
 * A glass theme gives some of its components a "surface" color instead of a
 * plain one. A surface is a reserved RGB565 value (red 31, green 1, never a
 * gray, never a color of the stock UI) that names a theme and a kind of glass.
 * KDContext recognizes it where it fills a rectangle, blends a mask or writes
 * text over it, and paints there, pixel by pixel at its place on the screen,
 * the theme's wallpaper as seen through that kind of glass. Every view that
 * fills its background with such a component becomes a pane of glass over one
 * continuous wallpaper, without knowing it.
 *
 * Every pixel painted is one of the 16 grays of the screen, dithered by an
 * ordered 4x4 matrix. While a glass theme is on, what is sent to the screen is
 * also brought to those 16 grays (Quantize): icons and data colors included. */
namespace KDGlass {

constexpr int k_numberOfLevels = 16;
constexpr int k_numberOfThemes = 4;

// The gray of [level], 0 (black) to 15 (white)
constexpr KDColor Gray(int level) {
  return KDColor::RGB888(level * 17, level * 17, level * 17);
}

enum class Surface : uint8_t {
  Wall = 0,  // the wallpaper itself
  Soft,      // the wallpaper blurred, under a light veil
  Panel,     // frosted glass: cells, cards
  Raised,    // brighter, more opaque glass: what is selected
  Chrome,    // the glass of bars and headers
  Sheet,     // the thick glass of pop-ups
  Well,      // a recess in the glass
  Dim,       // the wallpaper darkened, behind a pop-up
};
constexpr int k_numberOfSurfaces = 8;

constexpr uint16_t k_surfaceTag = 0xF820;
constexpr uint16_t k_surfaceTagMask = 0xFFE0;

// [theme] counts from 0, the first glass theme
constexpr KDColor SurfaceColor(int theme, Surface surface) {
  return KDColor::RGB16(k_surfaceTag | (theme << 3) |
                        static_cast<uint8_t>(surface));
}
constexpr bool IsSurface(KDColor color) {
  return (static_cast<uint16_t>(color) & k_surfaceTagMask) == k_surfaceTag;
}

// The 16 grays, from black
constexpr KDColor k_grays[k_numberOfLevels] = {
    Gray(0), Gray(1), Gray(2),  Gray(3),  Gray(4),  Gray(5),  Gray(6),  Gray(7),
    Gray(8), Gray(9), Gray(10), Gray(11), Gray(12), Gray(13), Gray(14), Gray(15)};

/* The pixel of [surface] at (x, y) on the screen. A plain color is returned
 * as it is. */
KDColor Pixel(KDColor surface, int x, int y);
/* The [n] pixels of [surface] from (x, y) rightwards, the same as Pixel gives
 * one by one but much faster: what is drawn a row at a time asks for this. */
void Row(KDColor surface, int x, int y, int n, KDColor* out);
// The same, for [h] rows of [w] from (x, y), one after the other in [out]
void Block(KDColor surface, int x, int y, int w, int h, KDColor* out);
// The gray that stands for [surface] where a single color is needed
KDColor Flat(KDColor surface);

// The nearest of the 16 grays (by luminance)
KDColor Quantize(KDColor color);
// The level of that gray, 0 to 15
uint8_t Level(KDColor color);

/* What the glyphs of a string blend to over glass, by the gray under them
 * and their coverage: worked out once each along the string. */
struct GlyphBlends {
  KDColor colors[k_numberOfLevels][16];
  uint16_t known[k_numberOfLevels] = {};
};

/* Text over a surface: [grayscales] are the glyph's coverage values,
 * [bitsPerPixel] each (4 at most), first pixel in the high bits. The pixels
 * are brought to the 16 grays already. */
void ColorizeGlyph(const uint8_t* grayscales, int bitsPerPixel, KDColor* out,
                   int width, int height, KDColor glyphColor, KDColor surface,
                   int x, int y, GlyphBlends* blends);

/* Whether a glass theme is on. Kandinsky's own answer is no; the userland,
 * which knows the preferences, answers for real (a strong definition). */
bool Active();

}  // namespace KDGlass
