#pragma once

#include <escher/layout_preferences.h>
#include <escher/theme/glass_themes.h>
#include <kandinsky/context.h>

/* Cooki glass: which glass theme and which layout are chosen (Settings), and
 * what the views that draw themselves need of them. Both are kept in five
 * spare bits of the global preferences: bits 0 to 2 the theme (0 is Classic,
 * the owner's look; 1 to 4 the glass themes), bits 3 and 4 the layout. */
namespace Escher::Glass {

enum class Layout : uint8_t { Vitrine = 0, Atlas = 1 };
constexpr int k_numberOfThemeChoices = 1 + KDGlass::k_numberOfThemes;
/* What Settings offers: the stock look (0), then Givre (1) and Minuit (3). Fumée (2) and Étain (4) are still
 * drawn by the code, but the owner keeps two: they are not offered, and a theme that is not one of these three
 * reads as Givre. */
constexpr int k_numberOfThemeMenuEntries = 3;
constexpr int k_themeOfMenuEntry[k_numberOfThemeMenuEntries] = {0, 1, 3};
constexpr int k_defaultTheme = 1;
constexpr int MenuEntryOfTheme(int theme) {
  for (int i = 0; i < k_numberOfThemeMenuEntries; i++) {
    if (k_themeOfMenuEntry[i] == theme) return i;
  }
  return MenuEntryOfTheme(k_defaultTheme);
}
constexpr int k_numberOfLayouts = 2;

constexpr uint8_t Encode(int theme, int layout) { return theme | layout << 3; }
inline int ThemeIndex() {
  int theme = LayoutPreferences::Glass() & 7;
  return theme < k_numberOfThemeChoices ? theme : k_defaultTheme;
}
inline int LayoutIndex() {
  int layout = (LayoutPreferences::Glass() >> 3) & 3;
  return layout < k_numberOfLayouts ? layout : 0;
}
inline bool On() { return ThemeIndex() != 0; }
inline Layout CurrentLayout() { return static_cast<Layout>(LayoutIndex()); }
// The tokens of the glass theme on: only when On()
inline const GlassTokens& Tokens() { return k_glassTokens[ThemeIndex() - 1]; }
inline KDColor Gray(uint8_t level) { return KDGlass::Gray(level); }
inline KDColor Surface(KDGlass::Surface surface) {
  return KDGlass::SurfaceColor(Tokens().theme, surface);
}
// The icons and the stock drawings of a glass theme are those of this theme
constexpr bool k_darkBase[KDGlass::k_numberOfThemes] = {false, true, true,
                                                        false};

/* A pane of glass: [surface] in a rounded rectangle over [under] (a surface
 * or a plain color). [edges] adds a light line along its top (Highlight), a
 * dark one along its bottom (Shadow) and a two pixel shadow cast below it
 * (Drop), drawn outside [rect]. Small panes have smaller corners. */
/* A rounded rectangle of [color] (a surface or a plain color) whose corners
 * are blended over what is already drawn under them: they are truly
 * transparent, over a wallpaper, a shadow or an app. */
void FillRoundedRect(KDContext* ctx, KDRect rect, KDColor color,
                     bool small = false);

/* What a pane drawn next over [pane] covers need not be painted first:
 * FillAroundPane fills [rect] with [color] and FillRoundedRectUnder draws
 * FillRoundedRect(rect, color), both only outside the body of the pane, as
 * they would show once it is drawn. */
void FillAroundPane(KDContext* ctx, KDRect rect, KDColor color, KDRect pane,
                    bool small = false);
void FillRoundedRectUnder(KDContext* ctx, KDRect rect, KDColor color,
                          KDRect pane, bool small = false);

enum Edges : uint8_t { Highlight = 1, Shadow = 2, Drop = 4, AllEdges = 7 };
/* [holes]: rects of the pane that views drawn next paint whole (labels): not
 * painted by the pane, each pixel being computed and sent once */
void DrawPane(KDContext* ctx, KDRect rect, KDGlass::Surface surface,
              KDColor under, uint8_t edges = AllEdges, bool small = false,
              const KDRect* holes = nullptr, int numberOfHoles = 0);

}  // namespace Escher::Glass
