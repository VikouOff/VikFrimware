#include <ion/timing.h>
#include <ion/usb.h>
#include <shared/drivers/serial_number.h>

#include <new>
#include <stdint.h>

#include "data_device.h"
#include "ring_buffer.h"

extern "C" {
/* First byte of the userland heap, see userland_shared.ld. This is where the
 * channel keeps its state: the userland has no allocator, the external apps
 * have a heap of their own, and no static variable can be added before
 * _external_apps_RAM_start, where the external apps expect the static data of
 * the userland to end. */
extern char _heap_start[];
}

namespace Ion {
namespace USB {
namespace Data {

namespace SerialNumber = Ion::Device::SerialNumber;
using Ion::Device::USB::DataDevice;
using Ion::Device::USB::RingBuffer;

constexpr static uint32_t k_magic = 0x55534244;  // "USBD"
constexpr static size_t k_receptionBufferSize = 1024;
constexpr static size_t k_emissionBufferSize = 1024;
constexpr static size_t k_transcriptSize = 768;
// Once the device is attached, the host has this time to enumerate it.
constexpr static uint64_t k_enumerationWindow = 3000;  // In milliseconds
// The reply to a DFU request has this time to leave before the device is
// detached.
constexpr static uint64_t k_dfuReplyDelay = 1000;  // In milliseconds
// The device stays detached that long before DFU mode is entered, so that the
// host sees it go and enumerates it again.
constexpr static uint64_t k_detachDuration = 150;  // In milliseconds
constexpr static uint64_t k_detachTimeOut = 5000;  // In milliseconds

enum class DFURequest : uint8_t { None, SendingReply, Detached };

struct Context {
  Context()
      : m_magic(k_magic),
        m_enabled(false),
        m_dfuRequest(DFURequest::None),
        m_time(0),
        m_fastUntil(0),
        m_version(0),
        m_reception(m_receptionBytes, sizeof(m_receptionBytes)),
        m_emission(m_emissionBytes, sizeof(m_emissionBytes)),
        m_transcript(m_transcriptBytes, sizeof(m_transcriptBytes)),
        m_device(&m_reception, &m_emission, m_serialNumber) {
    SerialNumber::copy(m_serialNumber);
  }
  bool isValid() const { return m_magic == k_magic; }

  uint32_t m_magic;
  bool m_enabled;
  DFURequest m_dfuRequest;
  // Time at which the DFU request was received, then at which the device was
  // detached
  uint64_t m_time;
  // Until then, the channel is polled often even if the host did not
  // configure the device yet
  uint64_t m_fastUntil;
  uint32_t m_version;
  RingBuffer m_reception;
  RingBuffer m_emission;
  // Last bytes that went through the channel
  RingBuffer m_transcript;
  DataDevice m_device;
  uint8_t m_receptionBytes[k_receptionBufferSize];
  uint8_t m_emissionBytes[k_emissionBufferSize];
  uint8_t m_transcriptBytes[k_transcriptSize];
  char m_serialNumber[SerialNumber::k_serialNumberLength + 1];
};

static Context* context() {
  return reinterpret_cast<Context*>((reinterpret_cast<uintptr_t>(_heap_start) +
                                     7) &
                                    ~(uintptr_t)7);
}

static Context* validContext() {
  Context* c = context();
  return c->isValid() ? c : nullptr;
}

/* Detaches the device: the host sees it go. */
static void detach(Context* c) {
  c->m_device.detach();
  c->m_device.didDetach();
}

/* Keeps a copy of the bytes that go through the channel. */
static void record(Context* c, const void* bytes, size_t size) {
  if (size > 0) {
    c->m_transcript.write(static_cast<const uint8_t*>(bytes), size);
    c->m_version++;
  }
}

// ion/include/ion/usb.h

void init() { new (context()) Context(); }

bool isEnabled() {
  Context* c = validContext();
  return c != nullptr && c->m_enabled;
}

bool enable() {
  Context* c = validContext();
  if (c == nullptr) {
    // The state was lost: build it again.
    init();
    c = context();
  }
  c->m_enabled = true;
  // The host enumerates the device as soon as it is attached
  c->m_fastUntil = Ion::Timing::millis() + k_enumerationWindow;
  return true;
}

bool disable() {
  Context* c = validContext();
  if (c == nullptr) {
    return false;
  }
  bool hostHadConfiguredTheDevice = c->m_device.isConfigured();
  c->m_enabled = false;
  c->m_dfuRequest = DFURequest::None;
  detach(c);
  c->m_reception.reset();
  c->m_emission.reset();
  return hostHadConfiguredTheDevice;
}

size_t available() {
  Context* c = validContext();
  return c == nullptr ? 0 : c->m_reception.readable();
}

size_t read(void* buffer, size_t size) {
  Context* c = validContext();
  if (c == nullptr) {
    return 0;
  }
  size_t read = c->m_reception.read(static_cast<uint8_t*>(buffer), size);
  record(c, buffer, read);
  return read;
}

size_t peek(void* buffer, size_t size) {
  Context* c = validContext();
  return c == nullptr ? 0
                      : c->m_reception.peek(static_cast<uint8_t*>(buffer), size);
}

size_t write(const void* data, size_t size) {
  Context* c = validContext();
  if (c == nullptr || !c->m_enabled) {
    // Nothing leaves on a disabled channel.
    return 0;
  }
  size_t written = c->m_emission.write(static_cast<const uint8_t*>(data), size);
  record(c, data, written);
  return written;
}

size_t readLine(char* buffer, size_t bufferSize) {
  Context* c = validContext();
  if (c == nullptr) {
    return 0;
  }
  size_t length = c->m_reception.readLine(buffer, bufferSize);
  record(c, buffer, length);
  return length;
}

uint32_t transcript(char* buffer, size_t bufferSize) {
  Context* c = validContext();
  if (c == nullptr || bufferSize == 0) {
    return 0;
  }
  size_t size =
      c->m_transcript.peek(reinterpret_cast<uint8_t*>(buffer), bufferSize - 1);
  // Only line feeds and printable ASCII characters are kept.
  for (size_t i = 0; i < size; i++) {
    uint8_t byte = static_cast<uint8_t>(buffer[i]);
    if ((byte < 0x20 || byte >= 0x7F) && byte != '\n') {
      buffer[i] = '.';
    }
  }
  buffer[size] = 0;
  return c->m_version;
}

bool isActive() {
  Context* c = validContext();
  if (c == nullptr) {
    return false;
  }
  if (c->m_dfuRequest == DFURequest::SendingReply) {
    return true;
  }
  /* Once the device is attached, the host has a moment to enumerate it:
   * the channel is polled often all along, and keeps being so while the host
   * configured it. */
  return c->m_enabled && Ion::USB::isPlugged() &&
         (c->m_device.isConfigured() ||
          Ion::Timing::millis() < c->m_fastUntil);
}

bool poll() {
  Context* c = validContext();
  if (c == nullptr) {
    return false;
  }
  uint64_t now = Ion::Timing::millis();
  if (c->m_dfuRequest == DFURequest::SendingReply) {
    /* Let the reply to the DFU request leave, then detach the device: the
     * DFU device will enumerate in its place. */
    c->m_device.poll();
    if ((c->m_emission.readable() == 0 &&
         !c->m_device.transferInProgress()) ||
        now - c->m_time > k_dfuReplyDelay) {
      detach(c);
      c->m_dfuRequest = DFURequest::Detached;
      c->m_time = now;
    }
    return false;
  }
  if (c->m_dfuRequest == DFURequest::Detached) {
    // Nothing until the apps enter DFU mode.
    if (now - c->m_time > k_detachTimeOut) {
      c->m_dfuRequest = DFURequest::None;
    }
    return false;
  }
  if (!c->m_enabled || !Ion::USB::isPlugged()) {
    return false;
  }
  if (c->m_device.isSoftDisconnected()) {
    // (Re)attach the device: the host enumerates it again.
    Ion::USB::enable();
    c->m_fastUntil = now + k_enumerationWindow;
  }
  bool transferred = c->m_device.poll();
  if (c->m_device.justReset()) {
    c->m_fastUntil = Ion::Timing::millis() + k_enumerationWindow;
  }
  /* Until the host has configured the device, it is answered at once, as the
   * DFU mode does: polled every few tens of ms, the Rx FIFO fills up and the
   * host's requests go unanswered (Linux: "device descriptor read, -71"). */
  uint64_t tick = Ion::Timing::millis();
  uint32_t pollsInTick = 0;
  while (!c->m_device.isConfigured() &&
         Ion::Timing::millis() < c->m_fastUntil && Ion::USB::isPlugged()) {
    transferred = c->m_device.poll() || transferred;
    if (c->m_device.justReset()) {
      c->m_fastUntil = Ion::Timing::millis() + k_enumerationWindow;
    }
    // A clock that stopped (the tests drive it by hand) must not hang here.
    if (Ion::Timing::millis() != tick) {
      tick = Ion::Timing::millis();
      pollsInTick = 0;
    } else if (++pollsInTick > (1 << 16)) {
      break;
    }
  }
  return transferred;
}

bool hostOpenedPort() {
  Context* c = validContext();
  return c != nullptr && c->m_enabled && c->m_device.hostOpenedPort();
}

void requestDFU() {
  Context* c = validContext();
  if (c == nullptr || c->m_dfuRequest != DFURequest::None) {
    return;
  }
  c->m_dfuRequest = DFURequest::SendingReply;
  c->m_time = Ion::Timing::millis();
}

bool takeDFURequest() {
  Context* c = validContext();
  if (c == nullptr || c->m_dfuRequest != DFURequest::Detached ||
      Ion::Timing::millis() - c->m_time < k_detachDuration) {
    return false;
  }
  c->m_dfuRequest = DFURequest::None;
  return true;
}

}  // namespace Data
}  // namespace USB
}  // namespace Ion
