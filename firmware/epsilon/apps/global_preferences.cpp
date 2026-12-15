#include "global_preferences.h"

#include "apps_container_helper.h"

#if !PLATFORM_DEVICE
#include <stdio.h>
#include <stdlib.h>
#endif

GlobalPreferences GlobalPreferences::GlobalPreferencesInstance;
GlobalPreferences::GlobalPreferencesData* GlobalPreferences::s_data = nullptr;

void GlobalPreferences::Init() {
  Ion::Storage::FileSystem::sharedFileSystem
      ->initSystemRecord<GlobalPreferencesData>();
  s_data = Ion::Storage::FileSystem::sharedFileSystem
               ->findSystemRecord<GlobalPreferencesData>();
#if !PLATFORM_DEVICE
  // Cooki glass: VIK_GLASS=<theme>,<layout> picks the look, for screenshots
  if (const char* glass = getenv("VIK_GLASS")) {
    int theme = 0, layout = 0;
    sscanf(glass, "%d,%d", &theme, &layout);
    s_data->m_combinedPreferences.padding = Escher::Glass::Encode(
        theme % Escher::Glass::k_numberOfThemeChoices,
        layout % Escher::Glass::k_numberOfLayouts);
  }
#endif
}

GlobalPreferences* GlobalPreferences::SharedGlobalPreferences() {
  assert(Ion::Storage::FileSystem::sharedFileSystem
             ->findSystemRecord<GlobalPreferencesData>() == s_data);
  return &GlobalPreferencesInstance;
}

void GlobalPreferences::setBrightnessLevel(int brightnessLevel) {
  if (s_data->m_brightnessLevel != brightnessLevel) {
    brightnessLevel = brightnessLevel < 0 ? 0 : brightnessLevel;
    brightnessLevel = brightnessLevel > Ion::Backlight::MaxBrightness
                          ? Ion::Backlight::MaxBrightness
                          : brightnessLevel;
    s_data->m_brightnessLevel = brightnessLevel;
    Ion::Backlight::setBrightness(s_data->m_brightnessLevel);
  }
}

int GlobalPreferences::sequencesInitialRank() const {
  switch (countryPreferences().sequencesInitialRank()) {
    case CountryPreferences::SequencesInitialRank::Zero:
      return 0;
    default:
      assert(countryPreferences().sequencesInitialRank() ==
             CountryPreferences::SequencesInitialRank::One);
      return 1;
  }
}
