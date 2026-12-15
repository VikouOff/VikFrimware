/* Events, preemption (Home/Back/any key while the userland is busy) and the
 * circuit breaker (checkpoints the userland jumps back to).
 *
 * The event state machine itself is the userland's own code
 * (shared/ion/src/shared/events.cpp and friends, compiled into this kernel),
 * so event numbers, texts and key repetition match the userland exactly. This
 * file provides what that code expects from a kernel. */
#include <ion/events.h>
#include <ion/src/shared/events.h>
#include <ion/src/shared/events_modifier.h>
#include <ion/src/shared/keyboard.h>
#include <ion/src/shared/keyboard_queue.h>
#include <ion/timing.h>

#include "kernel.h"
#include "regs.h"

namespace Power {
void suspend(bool);
}
namespace Kernel {
void suspend(bool);
}

using Ion::Keyboard::Key;
using Ion::Keyboard::State;

/* ---------------------------------------------------------------- circuit breaker
 * Checkpoint types, by priority: Home = 0, Back = 1, AnyKey = 2.
 * Status: Busy = 0, Interrupted = 1, Set = 2. */
namespace {
constexpr int k_types = 3;
/* Bytes of process stack kept from the frame up: the exception frame (FP
 * frame: 104 bytes) and the userland's setCheckpoint call chain above it. */
constexpr uint32_t k_snapshot = 256;

struct Context {
  uint32_t r4_r11[8];
  uint64_t d8_d15[8];
  uint32_t psp;
  uint32_t excReturn;
};
Context s_context[k_types];
uint8_t s_stack[k_types][k_snapshot];
bool s_valid[k_types];

enum class Pending { None, Set, Load };
volatile Pending s_pending = Pending::None;
volatile uint32_t s_pendingType = 0;
volatile uint32_t s_status = 1;  // Interrupted, as after a load
int s_locks = 0;
int s_deferredType = -1;

uint32_t currentPSP() {
  uint32_t psp;
  asm volatile("mrs %0, psp" : "=r"(psp));
  return psp;
}

void pend(Pending p, uint32_t type) {
  s_pendingType = type;
  s_pending = p;
  s_status = 0;  // Busy
  SCB_ICSR = ICSR_PENDSVSET;
}
}  // namespace

extern "C" {
/* Called by PendSV_Handler (handlers.S). */
__attribute__((used)) Context *cb_pending_context() {
  return s_pending == Pending::Set ? &s_context[s_pendingType] : nullptr;
}
__attribute__((used)) void cb_did_save() {
  uint32_t t = s_pendingType;
  const uint8_t *sp = reinterpret_cast<const uint8_t *>(s_context[t].psp);
  for (uint32_t i = 0; i < k_snapshot; i++) s_stack[t][i] = sp[i];
  s_valid[t] = true;
  s_pending = Pending::None;
  s_status = 2;  // Set
}
__attribute__((used)) Context *cb_context_to_load() {
  if (s_pending != Pending::Load) {
    return nullptr;
  }
  uint32_t t = s_pendingType;
  s_pending = Pending::None;
  s_status = 1;  // Interrupted
  if (!s_valid[t]) {
    return nullptr;
  }
  uint8_t *sp = reinterpret_cast<uint8_t *>(s_context[t].psp);
  for (uint32_t i = 0; i < k_snapshot; i++) sp[i] = s_stack[t][i];
  Ion::Keyboard::Queue::sharedQueue()->flush();
  return &s_context[t];
}
}

namespace Breaker {
bool hasCheckpoint(uint32_t type) {
  // A checkpoint above the current stack pointer is still live: its frame has
  // not been unwound.
  return type < k_types && s_valid[type] && currentPSP() < s_context[type].psp;
}
void unsetCheckpoint(uint32_t type) {
  for (uint32_t t = type; t < k_types; t++) s_valid[t] = false;
}
bool setCheckpoint(uint32_t type) {
  if (type >= k_types || hasCheckpoint(type) || s_pending != Pending::None) {
    return false;  // keep the oldest one
  }
  pend(Pending::Set, type);
  return true;
}
void loadCheckpoint(uint32_t type) {
  if (type >= k_types || !s_valid[type]) {
    return;
  }
  if (s_locks > 0) {
    s_deferredType = type;
    return;
  }
  for (uint32_t t = type + 1; t < k_types; t++) s_valid[t] = false;
  pend(Pending::Load, type);
}
uint32_t status() { return s_status; }
void lock() { s_locks++; }
void unlock() {
  if (s_locks > 0 && --s_locks == 0 && s_deferredType >= 0) {
    uint32_t t = s_deferredType;
    s_deferredType = -1;
    loadCheckpoint(t);
  }
}
}  // namespace Breaker

/* ---------------------------------------------------------------- events */
namespace Kernel {
bool s_dfuRunning = false;
}

namespace {
volatile bool s_ready = false;
volatile bool s_inGetEvent = false;
volatile uint64_t s_lastGetEventMillis = 0;
volatile uint64_t s_preemptiveState = 0;
bool s_lastPlugged = false, s_lastEnumerated = false;
constexpr uint64_t k_stallingDelay = 500;

bool preempt(bool stalling) {
  uint32_t primask = irqSave();
  State state(s_preemptiveState);
  s_preemptiveState = 0;
  irqRestore(primask);
  if (state == State(0)) {
    return false;
  }
  if (state.keyDown(Key::Home)) {
    if (Breaker::hasCheckpoint(0)) {
      Breaker::loadCheckpoint(0);
      return true;
    }
    return false;
  }
  if (state.keyDown(Key::OnOff)) {
    if (!stalling) {
      Kernel::suspend(true);
      Ion::Keyboard::Queue::sharedQueue()->push(State(Key::OnOff));
      return false;
    }
    // shortcut: no suspend from interrupt context; the Home checkpoint
    // interrupts the busy work and On/Off then reaches the userland as an event.
    if (Breaker::hasCheckpoint(0)) {
      Breaker::loadCheckpoint(0);
      return true;
    }
    return false;
  }
  if (!stalling) {
    return false;
  }
  if (state.keyDown(Key::Back) && Breaker::hasCheckpoint(1)) {
    Breaker::loadCheckpoint(1);
    return true;
  }
  if (Breaker::hasCheckpoint(2)) {
    Breaker::loadCheckpoint(2);
    return true;
  }
  return false;
}
}  // namespace

namespace Ion {
namespace Events {

bool handlePreemption(bool stalling) { return preempt(stalling); }
void setPreemptiveKeyboardState(Keyboard::State s) {
  if (s != Keyboard::State(0)) {
    s_preemptiveState = static_cast<uint64_t>(s);
  }
}
void resetPreemptiveKeyboardState() { s_preemptiveState = 0; }
void didPressNewKey() {}
void openURL(const char *) {}

Event getPlatformEvent() {
  bool enumerated = Kernel::usbEnumerated();
  if (enumerated != s_lastEnumerated) {
    s_lastEnumerated = enumerated;
    if (enumerated) {
      s_lastPlugged = Kernel::usbPlugged();
      return USBEnumeration;
    }
  }
  bool plugged = Kernel::usbPlugged();
  if (plugged != s_lastPlugged) {
    s_lastPlugged = plugged;
    return USBPlug;
  }
  return None;
}

bool waitForInterruptingEvent(int maximumDelay, int *timeout) {
  uint64_t start = Timing::millis();
  int elapsed = 0;
  bool occurred = false;
  while (elapsed < maximumDelay) {
    asm volatile("wfi");
    elapsed = static_cast<int>(Timing::millis() - start);
    if (!Keyboard::Queue::sharedQueue()->isEmpty() ||
        Kernel::usbPlugged() != s_lastPlugged ||
        Kernel::usbEnumerated() != s_lastEnumerated) {
      occurred = true;
      break;
    }
  }
  *timeout = *timeout > elapsed ? *timeout - elapsed : 0;
  return occurred;
}

const char *Event::text() const { return defaultText(); }

}  // namespace Events
}  // namespace Ion

namespace Kernel {

void initEvents() {
  Ion::Events::SharedState.init();
  Ion::Events::SharedModifierState.init();
  s_lastPlugged = false;
  s_lastEnumerated = false;
  s_lastGetEventMillis = Timing::millis();
  s_ready = true;
}

/* Every millisecond: scan the keyboard every 5 ms, and if the userland has
 * not asked for an event for a while, it is busy: let Home & co. interrupt it. */
void tick() {
  if (!s_ready) return;
  uint64_t now = Timing::millis();
  if (now % 5 == 0) {
    Ion::Keyboard::keyboardWasScanned(State(KeyboardDriver::scan()));
  }
  if (!s_inGetEvent && !s_dfuRunning && s_preemptiveState != 0 &&
      now - s_lastGetEventMillis > k_stallingDelay) {
    preempt(true);
  }
}

uint32_t getEvent(int *timeout) {
  s_inGetEvent = true;
  Ion::Events::Event e = Ion::Events::sharedGetEvent(timeout);
  s_lastGetEventMillis = Timing::millis();
  s_inGetEvent = false;
  return static_cast<uint8_t>(e);
}

uint32_t copyText(uint8_t eventId, char *buffer, size_t bufferSize) {
  return Ion::Events::sharedCopyText(eventId, buffer, bufferSize);
}
bool isDefined(uint8_t eventId) { return Ion::Events::sharedIsDefined(eventId); }

uint64_t keyboardScan() {
  State s(KeyboardDriver::scan());
  Ion::Keyboard::keyboardWasScanned(s);
  return static_cast<uint64_t>(s);
}
uint64_t keyboardPopState() { return static_cast<uint64_t>(Ion::Keyboard::popState()); }

void willExecuteDFU() {
  s_dfuRunning = true;
  volatile uint32_t *slotInfo = reinterpret_cast<volatile uint32_t *>(0x24000000u);
  slotInfo[0] = 0xEFEEDBBAu;
  slotInfo[1] = KERNEL_START + 8;
  slotInfo[2] = KERNEL_START + 0x20000;
  slotInfo[3] = 0xEFEEDBBAu;
  asm volatile("dsb");
  SCB_DCCMVAC = 0x24000000u;
  asm volatile("dsb");
}
void didExecuteDFU() {
  s_dfuRunning = false;
  s_preemptiveState = 0;
  s_lastGetEventMillis = Timing::millis();
}
bool shouldInterruptDFU(uint64_t exitKeys, bool bubbleUpEvents) {
  State s(KeyboardDriver::scan());
  if (static_cast<uint64_t>(s) & exitKeys) {
    if (bubbleUpEvents) {
      Ion::Keyboard::keyboardWasScanned(s);
    }
    return true;
  }
  return false;
}

void suspend(bool checkIfOnOffKeyReleased) {
  Power::suspend(checkIfOnOffKeyReleased);
  Ion::Keyboard::Queue::sharedQueue()->flush();
  Ion::Keyboard::resetMemoizedState();
  s_preemptiveState = 0;
}

}  // namespace Kernel

namespace Ion {
namespace Timing {
uint64_t millis() { return ::Timing::millis(); }
}  // namespace Timing
}  // namespace Ion
