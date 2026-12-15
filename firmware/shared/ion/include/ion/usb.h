#pragma once

#include <ion/keyboard.h>

namespace Ion {
namespace USB {

bool isPlugged();
bool isEnumerated();  // Speed-enumerated, to be accurate
void clearEnumerationInterrupt();

struct DFUParameters {
  constexpr static DFUParameters Blocking() {
    return {.exitKeys = Keyboard::State(Keyboard::Key::Back),
            .bubbleUpEvents = false};
  }
  constexpr static DFUParameters PassThrough() {
    return {.exitKeys = Keyboard::State(~0ULL), .bubbleUpEvents = true};
  }

  Keyboard::State exitKeys;
  bool bubbleUpEvents;
};

void DFU(DFUParameters parameters = {
             .exitKeys = Keyboard::State(Keyboard::Key::Back),
             .bubbleUpEvents = false});
void enable();
void disable();

/* While it is enabled and a host is plugged, the calculator is a USB serial
 * port (CDC-ACM) that a program on the host can open to exchange bytes with
 * the userland. The device stack is polled, not interrupted: poll() must be
 * called from the run loop of the apps, which must not wait for an event
 * longer than k_pollingInterval while isActive() is true. The channel yields
 * to DFU mode: the device of DFU mode takes over when the calculator enters
 * it. */
namespace Data {

constexpr static int k_pollingInterval = 20;  // In milliseconds

void init();
bool isEnabled();
bool enable();
/* Returns true if the host had configured the device. The caller then
 * usually goes to DFU mode, as if the cable had just been plugged. */
bool disable();
size_t available();
size_t read(void* buffer, size_t size);
// Copies the first bytes received without taking them out of the channel.
size_t peek(void* buffer, size_t size);
size_t write(const void* data, size_t size);
/* Moves the first text line received (its line feed included) out of the
 * channel, as a text string. Returns the length of that string: 0 when no
 * line was received. */
size_t readLine(char* buffer, size_t bufferSize);
/* Copies the last bytes that went through read, readLine and write into the
 * buffer, as a text string. Returns the version of this transcript, which
 * changes whenever bytes go through the channel. */
uint32_t transcript(char* buffer, size_t bufferSize);
bool isActive();
/* Returns true if bytes went through a bulk endpoint. */
bool poll();
/* True between the moment a program on the host opens the port and the
 * moment it closes it. */
bool hostOpenedPort();
/* Asks to leave the data mode for the DFU mode. */
void requestDFU();
/* Returns true once the device is detached and the host noticed it: the
 * caller re-attaches it and enters DFU mode. */
bool takeDFURequest();

}  // namespace Data

}  // namespace USB
}  // namespace Ion
