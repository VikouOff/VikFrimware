#pragma once

#include <ion/display.h>
#include <kandinsky/context.h>
#include <kandinsky/font.h>

namespace Home {

/* Cooki: the image drawn behind the Home screen. It is an external app made
 * by the wallpaper tool (deploy/firmware/custom/wallpaper), which shows the
 * image when launched. Its name is followed, at the next multiple of 4 bytes,
 * by:
 *
 *   k_magic (8 bytes), the width and the height (2 bytes each: those of the
 *   screen), the address of the pixels and that of the same pixels blurred
 *   (4 bytes each), each a KDColor per pixel, row after row.
 *
 * The first such app found is the wallpaper; without one, the firmware's own
 * (builtin_wallpaper.h) is. The blurred pixels make the
 * frosted surfaces (the bar, the names), and the whole wallpaper when it is
 * shown blurred. */
namespace Wallpaper {

constexpr static char k_magic[] = "VikWallp";

/* What the wallpaper is now. Kept in the Home app (Home::App::wallpaperState),
 * never in a global: the userland's own variables must not grow, the games
 * installed being linked for the RAM right after them. */
struct State {
  /* One dirty Home cell is composed here before its pixels reach the LCD.
   * This fits inside the existing shared app buffer. */
  constexpr static int k_cellWidth = 100;
  constexpr static int k_cellHeight = 100;
  KDColor cellPixels[k_cellWidth * k_cellHeight];
  const KDColor* pixels = nullptr;
  const KDColor* blurredPixels = nullptr;
  bool hidden = false;
  bool blurred = false;
};
constexpr static int k_headerSize = 20;  // what follows the name

// Looks for the wallpaper again: the external apps may have changed.
void Refresh();
// Whether there is a wallpaper, shown or not: always (the built-in one)
bool Exists();
void SetHidden(bool hidden);
void SetBlurred(bool blurred);
bool Shown();

/* Draws the wallpaper in [rect], given in the coordinates of the view being
 * drawn, at its place on the screen. Returns false (and draws nothing) when
 * there is no wallpaper to show. */
bool Draw(KDContext* ctx, KDRect rect);
/* Draws the blurred wallpaper under a veil of [tint], [opacity] of 255: a
 * frosted surface. With no wallpaper shown, draws [tint] alone. */
void DrawFrosted(KDContext* ctx, KDRect rect, KDColor tint, uint8_t opacity);

/* Draws [text] blended over what is already drawn, so that it can be written
 * on a picture. [turn] writes it along a side: going up (on the left side) or
 * down (on the right side), from [origin], the top left corner of the text in
 * any case. */
enum class Turn { None, Up, Down };
void DrawText(KDContext* ctx, const char* text, KDPoint origin,
              KDFont::Size font, KDColor color, Turn turn = Turn::None);
// The size of [text] written that way
KDSize TextSize(const char* text, KDFont::Size font, Turn turn = Turn::None);

}  // namespace Wallpaper

}  // namespace Home
