#pragma once

#include <escher/theme/color_picker.h>
#include <poincare/preferences.h>

namespace Escher {

/* [LayoutPreferences] is a singleton accessible via the [SharedPreferences]
 * instance.
 * The object gives access to an implementation of [Interface], which provides
 * settings/preferences for Escher layouting and whatnot. */
class LayoutPreferences {
 public:
  enum class LogarithmKeyEvent : char { Default, WithBaseTen };

  class Interface {
   public:
    virtual bool linearMode() const = 0;
    virtual LogarithmKeyEvent logarithmKeyEvent() const = 0;
    virtual Poincare::Preferences::PrintFloatMode displayMode() const = 0;
    virtual Escher::Theme theme() const = 0;
    // Cooki glass: the glass theme and layout (escher/glass.h), 0 if none
    virtual uint8_t glass() const { return 0; }
    virtual void setGlass(uint8_t) {}

    bool operator==(const Interface&) const = default;
  };

  static void Init(const Interface* preferences) {
    assert(preferences);
    s_preferences = preferences;
  }

  // The glass preference, 0 while the preferences are not there yet
  static uint8_t Glass() { return s_preferences ? s_preferences->glass() : 0; }

  const Interface* operator->() const {
    assert(s_preferences);
    return s_preferences;
  }

  static const LayoutPreferences PreferencesInstance;

 private:
  LayoutPreferences() = default;
  static const Interface* s_preferences;
};
static_assert(sizeof(LayoutPreferences) == 1,
              "LayoutPreferences should not contain anything");

inline constexpr const LayoutPreferences& SharedPreferences =
    LayoutPreferences::PreferencesInstance;

}  // namespace Escher
