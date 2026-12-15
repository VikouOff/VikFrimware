#pragma once

#include <kandinsky/glass.h>

#include "theme_container.h"

namespace Escher {

/* Cooki glass: the four glass themes. Each is a handful of gray levels (its
 * tokens) spread over every component; the backgrounds of lists, bars,
 * selections and pop-ups are glass surfaces (see kandinsky/glass.h), the rest
 * plain grays. Plain grays stay wherever a color is blended by the code that
 * uses it (contents of the apps, graphs, expressions). */
struct GlassTokens {
  uint8_t theme;  // KDGlass theme: its wallpaper and its panes
  uint8_t page, pageSoft;
  uint8_t text, strong, secondary, disabled;
  uint8_t accent, onAccent, accent2;
  uint8_t line, lineStrong, edgeHi, edgeLo;
  uint8_t chromeText, chromeSecondary;
  uint8_t data[10], dataLight[10];
};

constexpr ThemeContainer MakeGlassTheme(GlassTokens t) {
  auto g = [](uint8_t level) { return KDGlass::Gray(level); };
  auto s = [&t](KDGlass::Surface surface) {
    return KDGlass::SurfaceColor(t.theme, surface);
  };
  using S = KDGlass::Surface;
  ThemeContainer c{};
  c.WallScreen = s(S::Wall);
  c.WallScreenDark = s(S::Dim);
  c.DefaultBackground = g(t.page);
  c.DefaultCellBackground = s(S::Panel);
  c.BackgroundPopup = s(S::Sheet);
  c.BackgroundBoxTitle = s(S::Chrome);
  c.BackgroundButtonRow = s(S::Soft);
  c.BackgroundPieChartLegend = g(t.pageSoft);
  c.TransparencyBase = g(t.page);
  c.CalculationBorderEven = g(t.line);
  c.CalculationBorderOdd = g(t.line);
  c.CalculationBorderSelected = g(t.accent);
  c.CellEven = g(t.page);
  c.CellOdd = g(t.pageSoft);
  c.CellTableEven = g(t.page);
  c.CellTableOdd = g(t.pageSoft);
  c.ActiveTabSelected = s(S::Raised);
  c.InactiveTabSelected = s(S::Panel);
  c.SurfaceSelect = s(S::Raised);
  c.SurfaceSelectApps = s(S::Raised);
  c.TitleBar = s(S::Chrome);
  c.BannerPurple = s(S::Chrome);
  c.BannerElements = g(t.page);
  c.BannerGrayMiddle = g(t.pageSoft);
  c.BannerGrayDarkMiddle = s(S::Chrome);
  c.BannerGrayDark = s(S::Chrome);
  c.TextDefault = g(t.text);
  c.TextTables = g(t.text);
  c.TextBanner = g(t.text);
  c.TextDeactivated = g(t.disabled);
  c.TextSelect = g(t.strong);
  c.TextSelectDeactivated = g(t.secondary);
  c.TextSelectGrayDark = g(t.strong);
  c.TextSelectGrayVeryDark = g(t.strong);
  c.TextSelectPurple = g(t.accent2);
  c.TextGrayDark = g(t.secondary);
  c.TextGrayDarkMiddle = g(t.secondary);
  c.TextGrayVeryDark = g(t.strong);
  c.TextWhite = g(t.chromeText);
  c.TextChromeSecondary = g(t.chromeSecondary);
  c.TextPurple = g(t.accent2);
  c.ExpressionRequiredPlaceholder = g(t.accent);
  c.ExpressionOptionalPlaceholder = g(t.line);
  c.ScrollBarIndicator = g(t.lineStrong);
  c.ScrollBarBackground = s(S::Well);
  c.Cursor = g(t.text);
  c.BorderGrayMiddle = g(t.line);
  c.BorderGrayWhite = g(t.line);
  c.BorderGrayBright = g(t.line);
  c.BorderGrayDarkMiddle = g(t.lineStrong);
  c.BorderGrayDark = g(t.lineStrong);
  c.BorderPurple = g(t.lineStrong);
  c.BorderBoxTitleCell = g(t.lineStrong);
  c.BorderElementsBanner = g(t.line);
  c.SeparatorTitleBar = g(t.edgeLo);
  c.SeparatorTitleHeaders = g(t.edgeLo);
  c.ButtonLightBorderMain = g(t.lineStrong);
  c.ButtonLightBorderBottom = g(t.edgeLo);
  c.ButtonLightShadow1 = g(t.edgeLo);
  c.ButtonLightShadow2 = g(t.edgeHi);
  c.ButtonGrayBorder = g(t.lineStrong);
  c.ButtonGrayShadow = g(t.edgeLo);
  c.ButtonBackground = s(S::Raised);
  c.SwitchButtonActive = g(t.accent);
  c.SwitchButtonInactive = g(t.lineStrong);
  c.ToggleDotActive = g(t.accent);
  c.ToggleDotInactive = g(t.lineStrong);
  c.AxisMain = g(t.text);
  c.AxisLight = g(t.pageSoft);
  c.AxisMedium = g(t.line);
  c.AxisSecondary = g(t.lineStrong);
  c.GraphPolarGridLight = g(t.line);
  c.TangentGraph = g(t.strong);
  c.GraphIndicator = g(t.strong);
  c.GraphIndicatorSecondary = g(t.text);
  c.GraphPolarGridLabels = g(t.secondary);
  c.GraphSpecialLabels = g(t.strong);
  c.GraphInterestPoint = g(t.strong);
  c.Curve = g(t.accent);
  c.CurveHatchedArea = g(t.secondary);
  c.IntersectionArea = g(t.text);
  c.TokenWhite = g(t.onAccent);
  c.TokenMainColor = g(t.accent);
  c.TokenEllipsis = g(t.text);
  c.TokenBatteryLevel = g(t.chromeSecondary);
  c.TokenInactive = g(t.line);
  c.TokenInactiveSelected = g(t.line);
  c.TokenLowBattery = g(t.chromeText);
  c.DataDefault = g(t.text);
  c.DataRed = g(t.data[0]);
  c.DataBlue = g(t.data[1]);
  c.DataGreen = g(t.data[2]);
  c.DataYellow = g(t.data[3]);
  c.DataMagenta = g(t.data[4]);
  c.DataTurquoise = g(t.data[5]);
  c.DataPink = g(t.data[6]);
  c.DataOrange = g(t.data[7]);
  c.DataViolet = g(t.data[8]);
  c.DataMint = g(t.data[9]);
  c.DataRedLight = g(t.dataLight[0]);
  c.DataBlueLight = g(t.dataLight[1]);
  c.DataGreenLight = g(t.dataLight[2]);
  c.DataYellowLight = g(t.dataLight[3]);
  c.DataMagentaLight = g(t.dataLight[4]);
  c.DataTurquoiseLight = g(t.dataLight[5]);
  c.DataPinkLight = g(t.dataLight[6]);
  c.DataOrangeLight = g(t.dataLight[7]);
  c.DataVioletLight = g(t.dataLight[8]);
  c.DataMintLight = g(t.dataLight[9]);
  c.ElementsConnector = g(t.line);
  c.PythonText = g(t.text);
  c.PythonKeyword = g(t.accent2);
  c.PythonComment = g(t.disabled);
  c.PythonNumber = g(t.secondary);
  c.PythonOperator = g(t.accent2);
  c.PythonString = g(t.secondary);
  c.PythonAutocomplete = g(t.disabled);
  c.PythonGutterBackground = g(t.pageSoft);
  c.MagnifyIndicator = g(t.text);
  return c;
}

// The order of the choices in Settings: Classic (0, not glass) comes first
constexpr static GlassTokens k_glassTokens[KDGlass::k_numberOfThemes] = {
    // Givre: light. Pale glass over a winter sky, ink text
    {.theme = 0, .page = 14, .pageSoft = 13,
     .text = 1, .strong = 0, .secondary = 5, .disabled = 7,
     .accent = 2, .onAccent = 15, .accent2 = 4,
     .line = 11, .lineStrong = 8, .edgeHi = 15, .edgeLo = 9,
     .chromeText = 1, .chromeSecondary = 5,
     .data = {0, 6, 3, 9, 1, 5, 8, 2, 7, 4},
     .dataLight = {11, 12, 10, 11, 12, 10, 11, 12, 10, 11}},
    // Fumée: dark. Smoked glass, light text, silver accent
    {.theme = 1, .page = 2, .pageSoft = 3,
     .text = 15, .strong = 15, .secondary = 10, .disabled = 8,
     .accent = 13, .onAccent = 1, .accent2 = 11,
     .line = 5, .lineStrong = 7, .edgeHi = 8, .edgeLo = 0,
     .chromeText = 15, .chromeSecondary = 10,
     .data = {15, 10, 13, 8, 12, 9, 14, 11, 7, 6},
     .dataLight = {5, 4, 6, 5, 4, 6, 5, 4, 6, 5}},
    // Minuit: black. Glass darker than the night behind it, white accent
    {.theme = 2, .page = 0, .pageSoft = 1,
     .text = 14, .strong = 15, .secondary = 9, .disabled = 6,
     .accent = 15, .onAccent = 0, .accent2 = 11,
     .line = 3, .lineStrong = 5, .edgeHi = 6, .edgeLo = 0,
     .chromeText = 14, .chromeSecondary = 8,
     .data = {15, 9, 12, 7, 11, 8, 13, 10, 6, 5},
     .dataLight = {3, 2, 4, 3, 2, 4, 3, 2, 4, 3}},
    // Étain: mid gray. Pewter, light glass under a dark bar
    {.theme = 3, .page = 12, .pageSoft = 11,
     .text = 0, .strong = 0, .secondary = 4, .disabled = 6,
     .accent = 2, .onAccent = 15, .accent2 = 3,
     .line = 9, .lineStrong = 6, .edgeHi = 15, .edgeLo = 6,
     .chromeText = 15, .chromeSecondary = 12,
     .data = {0, 5, 2, 7, 1, 4, 3, 6, 8, 9},
     .dataLight = {9, 10, 8, 9, 10, 8, 9, 10, 8, 9}},
};

constexpr static ThemeContainer k_glassThemes[KDGlass::k_numberOfThemes] = {
    MakeGlassTheme(k_glassTokens[0]), MakeGlassTheme(k_glassTokens[1]),
    MakeGlassTheme(k_glassTokens[2]), MakeGlassTheme(k_glassTokens[3])};

}  // namespace Escher
