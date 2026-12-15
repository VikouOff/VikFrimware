#include <escher/glass.h>
#include <escher/layout_preferences.h>
#include <escher/palette.h>
#include <escher/theme/color_picker.h>
#include <escher/theme/dark_theme.h>
#include <escher/theme/light_theme.h>
#include <omg/unreachable.h>

namespace Escher {

KDColor ColorPicker::ResolveCustomColor(KDColor color) {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return color;
    case Theme::Dark:
      return Palette::DarkBackground;
    default:
      OMG_UNREACHABLE
  }
}

KDColor ColorPicker::ResolveCustomColorForHighlight(KDColor color) {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return color;
    case Theme::Dark:
      return Palette::DarkSelection;
    default:
      OMG_UNREACHABLE
  }
}

KDColor ColorPicker::ResolveCustomColorForText(KDColor color) {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return color;
    case Theme::Dark:
      return Palette::DarkText;
    default:
      OMG_UNREACHABLE
  }
}

ColorPicker::BlendLevel ColorPicker::GetBlendLevel() {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return BlendLevel::High;
    case Theme::Dark:
      return BlendLevel::Low;
    default:
      OMG_UNREACHABLE
  }
}

ColorPicker::SelectionThickness ColorPicker::GetSelectionThickness() {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return SelectionThickness::Simple;
    case Theme::Dark:
      return SelectionThickness::Double;
    default:
      OMG_UNREACHABLE
  }
}

bool ColorPicker::HasTableGrid() {
  switch (GetCurrentTheme()) {
    case Theme::Light:
      return false;
    case Theme::Dark:
      return true;
    default:
      OMG_UNREACHABLE
  }
}

Theme ColorPicker::GetCurrentTheme() { return SharedPreferences->theme(); }

KDColor ColorPicker::Get(Theme theme, ThemeComponent component) {
  if (int glass = Glass::ThemeIndex()) {
    // Cooki glass: a glass theme replaces both stock themes
    return k_glassThemes[glass - 1].get(component);
  }
  switch (theme) {
    case Theme::Light:
      return k_lightTheme.get(component);
    case Theme::Dark:
      return k_darkTheme.get(component);
    default:
      OMG_UNREACHABLE
  }
}

}  // namespace Escher

#if !PLATFORM_DEVICE
#include <stdlib.h>
#endif

/* Cooki glass: the screen keeps to its 16 grays while a glass theme is on.
 * In the simulator, VIK_GLASS_RAW=1 shows what is drawn before that: colors
 * left over by the code then stand out (deploy/firmware/custom/glass/tools). */
bool KDGlass::Active() {
#if !PLATFORM_DEVICE
  static bool raw = getenv("VIK_GLASS_RAW") != nullptr;
  if (raw) {
    return false;
  }
#endif
  return Escher::Glass::On();
}

