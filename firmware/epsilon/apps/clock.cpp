#include "clock.h"

#include <ion.h>

namespace Clock {

namespace {

constexpr uint32_t k_day = 24 * 60 * 60 * 1000;

/* In the storage rather than in a static, which would move where the external
 * apps' RAM starts (see the .bss section in userland_shared.ld) */
struct __attribute__((packed)) ClockData {
  constexpr static char k_recordName[] = "ck";
  // ms of the day when millis() was 0; k_unset: not set
  uint32_t offset = k_unset;
  constexpr static uint32_t k_unset = UINT32_MAX;
};

ClockData* Data() {
  return Ion::Storage::FileSystem::sharedFileSystem
      ->findSystemRecord<ClockData>();
}

}  // namespace

void Init() {
  Ion::Storage::Record record(ClockData::k_recordName,
                              Ion::Storage::systemExtension);
  if (Ion::Storage::FileSystem::sharedFileSystem->hasRecord(record)) {
    // A copy of the storage from before a reset: its time no longer holds
    Data()->offset = ClockData::k_unset;
  } else {
    Ion::Storage::FileSystem::sharedFileSystem->initSystemRecord<ClockData>();
  }
}

bool IsSet() { return Data()->offset != ClockData::k_unset; }

int MinutesOfDay() {
  uint64_t ms = Ion::Timing::millis() % k_day + Data()->offset;
  return (ms % k_day) / 60000;
}

void Set(int minutesOfDay) {
  minutesOfDay = ((minutesOfDay % 1440) + 1440) % 1440;
  uint32_t now = Ion::Timing::millis() % k_day;
  Data()->offset = (uint64_t(minutesOfDay) * 60000 + k_day - now) % k_day;
}

}  // namespace Clock
