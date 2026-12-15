#include <ion/usb.h>
#include <string.h>

namespace Ion {
namespace USB {

bool s_plugged = false;

void togglePlug() { s_plugged = !s_plugged; }

bool isPlugged() { return s_plugged; }

bool isEnumerated() {
  // Unused on simulator
  return false;
}

void clearEnumerationInterrupt() {}

void enable() {}

void disable() {}

void DFU(DFUParameters) {}

namespace Data {

/* No host is bound to the channel on the simulator: only the transcript
 * keeps what the userland writes on it. */

constexpr static size_t k_transcriptSize = 256;

static bool s_enabled = false;
static char s_transcript[k_transcriptSize];
static uint32_t s_version = 0;

static void appendToTranscript(const void* data, size_t size) {
  size_t length = strlen(s_transcript);
  if (length + size >= k_transcriptSize) {
    // Keep the end of the transcript
    size_t discarded = length + size - k_transcriptSize + 1;
    memmove(s_transcript, s_transcript + discarded, length - discarded);
    length -= discarded;
  }
  memcpy(s_transcript + length, data, size);
  s_transcript[length + size] = 0;
}

void init() {
  s_enabled = false;
  s_transcript[0] = 0;
  s_version = 0;
}

bool isEnabled() { return s_enabled; }

bool enable() {
  if (!s_enabled) {
    s_enabled = true;
    write("USB data channel on\n", 21);
  }
  return true;
}

bool disable() {
  s_enabled = false;
  return false;
}

size_t available() { return 0; }

size_t read(void*, size_t) { return 0; }

size_t peek(void*, size_t) { return 0; }

size_t readLine(char* buffer, size_t) {
  buffer[0] = 0;
  return 0;
}

size_t write(const void* data, size_t size) {
  appendToTranscript(data, size);
  s_version++;
  return size;
}

uint32_t transcript(char* buffer, size_t bufferSize) {
  strlcpy(buffer, s_transcript, bufferSize);
  return s_version;
}

bool isActive() { return false; }

bool poll() { return false; }

bool hostOpenedPort() { return false; }

void requestDFU() {}

bool takeDFURequest() { return false; }

}  // namespace Data
}  // namespace USB
}  // namespace Ion
