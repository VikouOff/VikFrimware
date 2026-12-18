/* The SVC table: index = number in shared/ion/src/device/shared/drivers/svcall.h.
 * Each entry is called with the caller's r0-r3 (and s0-s15), its results go
 * back in r0-r1 (or s0). Signatures follow the userland stubs in
 * shared/ion/src/device/userland/drivers/. */
#include <ion/events.h>
#include <ion/src/shared/events_modifier.h>

#include "kernel.h"
#include "regs.h"

namespace Battery {
float voltage();
uint32_t level(bool);
bool isCharging();
}  // namespace Battery
namespace Power {
void selectStandbyMode(bool);
[[noreturn]] void standby();
}  // namespace Power
namespace Reset {
[[noreturn]] void core();
uint32_t lastResetType();
}  // namespace Reset
namespace Kernel {
uint32_t getEvent(int *timeout);
uint32_t copyText(uint8_t eventId, char *buffer, size_t bufferSize);
bool isDefined(uint8_t eventId);
uint64_t keyboardScan();
uint64_t keyboardPopState();
void willExecuteDFU();
void didExecuteDFU();
bool shouldInterruptDFU(uint64_t exitKeys, bool bubbleUpEvents);
void suspend(bool checkIfOnOffKeyReleased);
}  // namespace Kernel
namespace Ion {
namespace Device {
namespace Base64 {
void encode(const unsigned char *input, unsigned int inputLength, char *output);
}
}  // namespace Device
}  // namespace Ion

namespace {

/* Clearance: NumWorks (0) until the userland asks for external apps (1);
 * an unauthenticated userland would be ThirdParty (2). */
uint32_t s_clearance = 0;
uint32_t clearanceLevel() { return s_clearance; }
void clearanceForExternalApps() {
  if (s_clearance == 0) s_clearance = 1;
}
void clearanceForUnauthenticatedUserland(uint32_t) { s_clearance = 2; }

// Same algorithm as the STM32 CRC unit's reset configuration (and as
// Ion::crc32Byte in the simulator): poly 0x04C11DB7, init ~0, words MSB first.
uint32_t crcEat(uint32_t crc, uint8_t b) {
  crc ^= static_cast<uint32_t>(b) << 24;
  for (int i = 0; i < 8; i++) crc = (crc & 0x80000000) ? (crc << 1) ^ 0x04C11DB7 : crc << 1;
  return crc;
}
uint32_t crc32Byte(const uint8_t *data, size_t length) {
  if (length == 0) return 0;
  uint32_t crc = 0xFFFFFFFF;
  size_t words = length / 4;
  for (size_t i = 0; i < words; i++)
    for (int j = 3; j >= 0; j--) crc = crcEat(crc, data[4 * i + j]);
  for (size_t i = words * 4; i < length; i++) crc = crcEat(crc, data[i]);
  return crc;
}
uint32_t crc32Word(const uint32_t *data, size_t length) {
  return crc32Byte(reinterpret_cast<const uint8_t *>(data), length * 4);
}

// LED: the N0120 has none we drive; keep the values the userland sets.
uint32_t s_ledColor = 0;
uint32_t ledGetColor() { return s_ledColor; }
void ledSetColor(uint32_t c) { s_ledColor = c; }
void ledSetBlinking(uint16_t, float) {}
uint32_t ledUpdateWithPlugAndCharge() { return s_ledColor; }
void ledSetLock(bool) {}

void postPushMulticolor(int, int) {}
void setSpinner(bool) {}

const char *fccId() { return "2ALWP-N0120"; }
uint32_t pcbVersion() { return ~PCB_VERSION_WORD; }
uint32_t compilationFlags() { return 0; }
uint32_t bootloaderCRC32() { return 0; }

/* The hardware RNG can stop answering (seed or clock error, or a clock the bootloader left elsewhere): waiting
 * for it forever froze every game that asks for a random number. Wait a bounded time, restart it after an error,
 * and fall back on a software generator so random() always returns. */
static uint32_t s_softRandom = 0;
static uint32_t softRandom() {
  uint32_t x = s_softRandom;
  if (x == 0) {
    x = SYST_CVR ^ static_cast<uint32_t>(Timing::millis()) ^ 0x9E3779B9u;
    if (x == 0) x = 1;
  }
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  s_softRandom = x;
  return x;
}

uint32_t random() {
  for (int attempt = 0; attempt < 2; attempt++) {
    for (uint32_t i = 0; i < 100000u; i++) {
      uint32_t sr = RNG_SR;
      if (sr & ((1u << 2) | (1u << 6) | (1u << 1) | (1u << 5))) break;  // SECS, SEIS, CECS, CEIS
      if (sr & 1u) {
        uint32_t v = RNG_DR;
        if (v != 0) return v ^ softRandom();
      }
    }
    // Restart it: clear the error flags and turn it off and on.
    RNG_SR = 0;
    RNG_CR &= ~(1u << 2);
    RNG_CR |= 1u << 2;
  }
  return softRandom();
}

void serialNumberCopy(char *buffer) {
  Ion::Device::Base64::encode(reinterpret_cast<const unsigned char *>(UNIQUE_ID_ADDR), 12,
                              buffer);
  buffer[16] = 0;
}

void massErase(bool) {}  // refused: it would erase this kernel
bool eraseSector(int i, bool) { return Flash::eraseSector(i); }
bool writeMemory(uint8_t *d, const uint8_t *s, size_t n, bool) { return Flash::writeMemory(d, s, n); }

uint64_t millis() { return Timing::millis(); }
void msleep(uint32_t ms) { Timing::msleep(ms); }
void usleep(uint32_t us) { Timing::usleep(us); }

bool usbIsPlugged() { return Kernel::usbPlugged(); }

#define E(f) reinterpret_cast<void *>(f)
}  // namespace

extern "C" __attribute__((used)) void *const svc_table[SVC_COUNT] = {
    E(clearanceLevel),                       // 0
    E(Backlight::brightness),                // 1
    E(Backlight::setBrightness),             // 2
    E(Battery::isCharging),                  // 3
    E(Battery::level),                       // 4
    E(Battery::voltage),                     // 5
    E(clearanceForExternalApps),             // 6
    E(clearanceForUnauthenticatedUserland),  // 7
    E(Breaker::hasCheckpoint),               // 8
    E(Breaker::loadCheckpoint),              // 9
    E(Breaker::lock),                        // 10
    E(Breaker::setCheckpoint),               // 11
    E(Breaker::status),                      // 12
    E(Breaker::unlock),                      // 13
    E(Breaker::unsetCheckpoint),             // 14
    E(crc32Byte),                            // 15
    E(crc32Word),                            // 16
    E(postPushMulticolor),                   // 17
    E(Display::pullRect),                    // 18
    E(Display::pushRect),                    // 19
    E(Display::pushRectUniform),             // 20
    E(Display::waitForVBlank),               // 21
    E(Kernel::copyText),                     // 22
    E(Kernel::getEvent),                     // 23
    E(Kernel::isDefined),                    // 24
    nullptr,                                 // 25: unused
    E(Ion::Events::setShiftAlphaStatus),     // 26
    E(setSpinner),                           // 27
    E(Ion::Events::shiftAlphaStatus),        // 28
    E(fccId),                                // 29
    E(eraseSector),                          // 30
    E(massErase),                            // 31
    E(writeMemory),                          // 32
    E(Kernel::keyboardPopState),             // 33
    E(Kernel::keyboardScan),                 // 34
    E(ledGetColor),                          // 35
    E(ledSetBlinking),                       // 36
    E(ledSetColor),                          // 37
    E(ledUpdateWithPlugAndCharge),           // 38
    E(pcbVersion),                           // 39
    nullptr,                                 // 40: unused
    nullptr,                                 // 41: unused
    E(Power::selectStandbyMode),             // 42
    E(Power::standby),                       // 43
    E(Kernel::suspend),                      // 44
    E(random),                               // 45
    E(Reset::core),                          // 46
    E(serialNumberCopy),                     // 47
    E(millis),                               // 48
    E(msleep),                               // 49
    E(usleep),                               // 50
    E(Kernel::didExecuteDFU),                // 51
    E(usbIsPlugged),                         // 52
    E(Kernel::shouldInterruptDFU),           // 53
    E(Kernel::willExecuteDFU),               // 54
    E(Ion::Events::longPressCounter),        // 55
    E(compilationFlags),                     // 56
    E(bootloaderCRC32),                      // 57
    E(ledSetLock),                           // 58
    E(Reset::lastResetType),                 // 59
};
static_assert(SVC_COUNT == 60, "svcall.h has 60 calls");
