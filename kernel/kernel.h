#pragma once
#include <stddef.h>
#include <stdint.h>

// Linker symbols (link.ld)
extern "C" char _kernel_start, _kernel_end;
#define KERNEL_START reinterpret_cast<uint32_t>(&_kernel_start)
#define KERNEL_END (KERNEL_START + 0x10000u)

static inline uint32_t irqSave() {
  uint32_t primask;
  asm volatile("mrs %0, primask; cpsid i" : "=r"(primask)::"memory");
  return primask;
}
static inline void irqRestore(uint32_t primask) {
  asm volatile("msr primask, %0" ::"r"(primask) : "memory");
}

namespace Timing {
void init();
uint64_t millis();
uint64_t micros();
void usleep(uint32_t us);
void msleep(uint32_t ms);
}  // namespace Timing

namespace Display {
void init();
void sleep(bool asleep);
void pushRect(uint32_t xy, uint32_t wh, const uint16_t *pixels);
void pushRectUniform(uint32_t xy, uint32_t wh, uint16_t color);
void pullRect(uint32_t xy, uint32_t wh, uint16_t *pixels);
bool waitForVBlank();
void fill(uint16_t color);
}  // namespace Display

namespace Backlight {
void init();
void setBrightness(uint8_t b);
uint8_t brightness();
void off();
}  // namespace Backlight

namespace KeyboardDriver {
void init();
uint64_t scan();
}  // namespace KeyboardDriver

namespace Flash {
bool eraseSector(int i);
bool writeMemory(uint8_t *destination, const uint8_t *source, uint32_t length);
}  // namespace Flash

namespace Kernel {
void tick();               // SysTick, every millisecond
void initEvents();
bool usbPlugged();
bool usbEnumerated();
void usbInit();
extern bool s_dfuRunning;
}  // namespace Kernel

namespace Breaker {
bool hasCheckpoint(uint32_t type);
bool setCheckpoint(uint32_t type);
void loadCheckpoint(uint32_t type);
void unsetCheckpoint(uint32_t type);
uint32_t status();
void lock();
void unlock();
}  // namespace Breaker
