#include <assert.h>
#include <ion/external_apps.h>

namespace Ion {
namespace ExternalApps {

App::App(uint8_t*) {}

const uint32_t App::APILevel() const { return 0; }

const char* App::name() const { return ""; }

uint32_t App::iconSize() const { return 0; }

const uint8_t* App::iconData() const { return nullptr; }

void* App::entryPoint() const { return nullptr; }

void App::eraseMagicCode() {}

uint32_t App::size() const { return 0; }

AppIterator& AppIterator::operator++() { return *this; }

AppIterator Apps::begin() const { return AppIterator(nullptr); }

int numberOfApps(bool isExamModeActive) { return 0; }

void deleteApps(bool isExamModeActive, bool keepAfterCrash) {}

bool allowThirdParty() { return false; }

bool addressWithinExternalAppsSection(const uint8_t* address) {
  return false;
}

bool zone(int, const uint8_t** start, const uint8_t** end) {
  *start = *end = nullptr;
  return false;
}

void updateClearanceLevel(bool isExamModeActive) {
  assert(numberOfApps(isExamModeActive) == 0);
}

}  // namespace ExternalApps
}  // namespace Ion
