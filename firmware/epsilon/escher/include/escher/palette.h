#pragma once

#include <kandinsky/color.h>

/* TODO: Palette should be hidden once all colors are accessed through a
 * ThemeComponent. */

namespace Escher {

/* The light ("Daybreak") and dark ("Midnight") themes share the same navy
 * chrome (title bar, tab bar, pop-ups, stacked headers) and the same two
 * accents:
 * - the main accent is cyan. It is dark enough (teal) to carry white content
 *   in the light theme and bright enough to carry navy content in the dark
 *   theme;
 * - the secondary accent is violet, deep in the light theme and pale in the
 *   dark theme.
 * UI text colors have a contrast ratio of at least 4.4:1 on the surfaces they
 * are drawn on (4.1:1 for deactivated text on a selected row in the light
 * theme). Python comments and keywords keep their stock hues. */
class Palette {
 public:
  constexpr static KDColor White = KDColor::RGB24(0xffffff);
  constexpr static KDColor Black = KDColor::RGB24(0x000000);

  // Neutrals used outside of the theme system (Elements, hardware tests and
  // the "gray" color name of the ion Python module)
  constexpr static KDColor GrayWhite = KDColor::RGB24(0xf5f5f5);
  constexpr static KDColor GrayBright = KDColor::RGB24(0xececec);
  constexpr static KDColor GrayMiddle = KDColor::RGB24(0xd9d9d9);
  constexpr static KDColor GrayDark = KDColor::RGB24(0xa7a7a7);

  // Chrome shared by both themes, from the darkest to the lightest step
  constexpr static KDColor Chrome = KDColor::RGB24(0x1D2D52);
  constexpr static KDColor ChromeLight = KDColor::RGB24(0x2F4573);
  constexpr static KDColor ChromeLighter = KDColor::RGB24(0x3E5484);
  // Lines and secondary text drawn inside the chrome
  constexpr static KDColor ChromeLine = KDColor::RGB24(0x101B36);
  constexpr static KDColor ChromeTextSecondary = KDColor::RGB24(0x9FB4D5);

  // Accents: Teal and Aqua are the main accent, VioletDeep and Violet the
  // secondary one
  constexpr static KDColor Teal = KDColor::RGB24(0x0A7183);
  constexpr static KDColor Aqua = KDColor::RGB24(0x7ADBE5);
  constexpr static KDColor VioletDeep = KDColor::RGB24(0x5B4BD0);
  constexpr static KDColor Violet = KDColor::RGB24(0xAC9EF5);

  constexpr static KDColor LowBattery = KDColor::RGB24(0xf30211);

  /* Light theme: cool whites, navy text. NavyDeep is both the text color and
   * the content color of accent fills. */
  constexpr static KDColor LightBackground = KDColor::RGB24(0xEEF3FB);
  constexpr static KDColor LightSurface = KDColor::RGB24(0xFFFFFF);
  constexpr static KDColor LightSurfaceSoft = KDColor::RGB24(0xF7F9FD);
  constexpr static KDColor LightRecessed = KDColor::RGB24(0xE2EAF7);
  constexpr static KDColor LightSelection = KDColor::RGB24(0xD5E2F8);
  constexpr static KDColor LightBorder = KDColor::RGB24(0xC9D5EA);
  constexpr static KDColor LightBorderStrong = KDColor::RGB24(0x9FB0CC);
  constexpr static KDColor NavyDeep = KDColor::RGB24(0x101B36);
  constexpr static KDColor LightTextStrong = KDColor::RGB24(0x2A3A5E);
  constexpr static KDColor LightTextSecondary = KDColor::RGB24(0x5B6B8C);
  constexpr static KDColor LightTextDisabled = KDColor::RGB24(0x64748F);
  constexpr static KDColor LightPythonComment = KDColor::RGB24(0x5A734C);
  constexpr static KDColor LightPythonKeyword = KDColor::RGB24(0xD73A49);
  constexpr static KDColor LightPythonGhostText = KDColor::RGB24(0xBFC8D8);

  /* Dark theme: navy backgrounds, light text. NavyDeep is the content color
   * of accent fills. */
  constexpr static KDColor DarkBackground = KDColor::RGB24(0x101B36);
  constexpr static KDColor DarkSurface = KDColor::RGB24(0x1D2D52);
  constexpr static KDColor DarkSurfaceSoft = KDColor::RGB24(0x19284B);
  constexpr static KDColor DarkRecessed = KDColor::RGB24(0x16244A);
  constexpr static KDColor DarkSelection = KDColor::RGB24(0x2A3D6B);
  constexpr static KDColor DarkBorder = KDColor::RGB24(0x3E5484);
  constexpr static KDColor DarkBorderStrong = KDColor::RGB24(0x56699A);
  constexpr static KDColor DarkText = KDColor::RGB24(0xE8F2FF);
  constexpr static KDColor DarkTextSoft = KDColor::RGB24(0xC9D6EC);
  constexpr static KDColor DarkTextSecondary = ChromeTextSecondary;
  constexpr static KDColor DarkTextDisabled = KDColor::RGB24(0x7F93B8);
  constexpr static KDColor DarkPythonComment = KDColor::RGB24(0x86A08F);
  constexpr static KDColor DarkPythonKeyword = KDColor::RGB24(0xFF7B84);
  constexpr static KDColor DarkPythonOperator = KDColor::RGB24(0xFF8A93);
  constexpr static KDColor DarkPythonGhostText = KDColor::RGB24(0x56699A);

  /* Stock data colors. They carry a meaning (color names of the ion Python
   * module...) and their light variants are the pastel fills of the tables and
   * charts; the themes use the Data colors below. */
  constexpr static KDColor Red = KDColor::RGB24(0xff000c);
  constexpr static KDColor RedLight = KDColor::RGB24(0xffcccc);
  constexpr static KDColor Magenta = KDColor::RGB24(0xff0588);
  constexpr static KDColor MagentaLight = KDColor::RGB24(0xffd9eb);
  constexpr static KDColor Turquoise = KDColor::RGB24(0x60c1ec);
  constexpr static KDColor TurquoiseLight = KDColor::RGB24(0xd0edff);
  constexpr static KDColor Pink = KDColor::RGB24(0xff99aa);
  constexpr static KDColor PinkLight = KDColor::RGB24(0xffe3e7);
  constexpr static KDColor Blue = KDColor::RGB24(0x5075f2);
  constexpr static KDColor BlueLight = KDColor::RGB24(0xdce3fd);
  constexpr static KDColor Orange = KDColor::RGB24(0xfe871f);
  constexpr static KDColor OrangeLight = KDColor::RGB24(0xffc89a);
  constexpr static KDColor Green = KDColor::RGB24(0x50c102);
  constexpr static KDColor GreenLight = KDColor::RGB24(0xdcf3cc);
  constexpr static KDColor Yellow = KDColor::RGB24(0xffb734);
  constexpr static KDColor YellowLight = KDColor::RGB24(0xffebc7);
  constexpr static KDColor Brown = KDColor::RGB24(0x8d7350);
  constexpr static KDColor Purple = KDColor::RGB24(0x6e2d79);
  constexpr static KDColor Cyan = KDColor::RGB24(0x00ffff);
  constexpr static KDColor VioletLight = KDColor::RGB24(0xd7b3ff);
  constexpr static KDColor Mint = KDColor::RGB24(0x00c6b1);
  constexpr static KDColor MintLight = KDColor::RGB24(0xb1fef7);

  /* Data colors of the themes: function curves, statistics series, table
   * headers. They keep the hues of the stock data colors above (the stock
   * violet is DataViolet).
   * - light: darkened to be readable on the white surfaces (at least 3:1 for
   *   every curve, 4.5:1 for red and blue, the colors of the first series);
   * - dark: the stock lightened variants (Violet is lightened further). */
  constexpr static KDColor DataRed = KDColor::RGB24(0xe6000a);
  constexpr static KDColor DataBlue = KDColor::RGB24(0x3d63e5);
  constexpr static KDColor DataGreen = KDColor::RGB24(0x3b9503);
  constexpr static KDColor DataYellow = KDColor::RGB24(0xb88425);
  constexpr static KDColor DataMagenta = KDColor::RGB24(0xd80474);
  constexpr static KDColor DataTurquoise = KDColor::RGB24(0x4387a6);
  constexpr static KDColor DataPink = KDColor::RGB24(0xb86e7a);
  constexpr static KDColor DataOrange = KDColor::RGB24(0xbc6417);
  constexpr static KDColor DataViolet = KDColor::RGB24(0x8d37e9);
  constexpr static KDColor DataMint = KDColor::RGB24(0x008f73);
  // Variants used in the dark theme
  constexpr static KDColor RedDark = KDColor::RGB24(0xFF6B70);
  constexpr static KDColor BlueDark = KDColor::RGB24(0x7B96F9);
  constexpr static KDColor GreenDark = KDColor::RGB24(0x4AB300);
  constexpr static KDColor YellowDark = KDColor::RGB24(0xFFB531);
  constexpr static KDColor MagentaDark = KDColor::RGB24(0xFF6BBA);
  constexpr static KDColor TurquoiseDark = KDColor::RGB24(0xA6DAF2);
  constexpr static KDColor PinkDark = KDColor::RGB24(0xFFD6DC);
  constexpr static KDColor OrangeDark = KDColor::RGB24(0xFFA352);
  constexpr static KDColor VioletDark = KDColor::RGB24(0xAC66FA);
};

}  // namespace Escher
