#pragma once

#include <stdint.h>

/* Cooki: a clock set by hand. The calculator has no clock of its own the
 * userland can read: the time is counted from Ion::Timing::millis(), which
 * starts again at each reset, so the clock is forgotten then. */
namespace Clock {

void Init();
bool IsSet();
// 0 to 1439
int MinutesOfDay();
void Set(int minutesOfDay);

}  // namespace Clock
