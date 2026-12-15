#pragma once

#include <config/usb.h>
#include <stdint.h>

#include "data_descriptors.h"
#include "ring_buffer.h"
#include "stack/descriptor/device_descriptor.h"
#include "stack/descriptor/language_id_string_descriptor.h"
#include "stack/descriptor/static_descriptor.h"
#include "stack/descriptor/string_descriptor.h"
#include "stack/device.h"
#include "stack/interface.h"

namespace Ion {
namespace Device {
namespace USB {

/* The communication interface of the data device: it takes the CDC requests
 * of the host, and remembers whether a program opened the port. */
class CDCInterface : public Interface {
 public:
  CDCInterface(Endpoint0* ep0) : Interface(ep0), m_dtr(false) {}
  bool hostOpenedPort() const { return m_dtr; }
  /* After a USB reset, the host has to open the port again. */
  void forgetHost() { m_dtr = false; }
  void wholeDataReceivedCallback(SetupPacket* request, uint8_t* transferBuffer,
                                 uint16_t* transferBufferLength) override;

 protected:
  void setActiveInterfaceAlternative(uint8_t) override {}
  uint8_t getActiveInterfaceAlternative() override { return 0; }
  bool processSetupInRequest(SetupPacket* request, uint8_t* transferBuffer,
                             uint16_t* transferBufferLength,
                             uint16_t transferBufferMaxLength) override;

 private:
  // CDC requests
  enum class CDCRequest : uint8_t {
    SetLineCoding = 0x20,
    GetLineCoding = 0x21,
    SetControlLineState = 0x22,
  };

  static constexpr size_t k_lineCodingSize = 7;

  bool m_dtr;
  // The device ignores the line coding. It starts with 115200 bauds, 1 stop
  // bit, no parity, 8 data bits.
  uint8_t m_lineCoding[k_lineCodingSize] = {0x00, 0xC2, 0x01, 0x00,
                                            0x00, 0x00, 0x08};
};

/* The device of the data mode: the CDC-ACM function described in
 * data_descriptors.h. It is polled, never interrupted. The bytes received on
 * the bulk OUT endpoint go to the reception buffer, the bytes of the emission
 * buffer leave through the bulk IN endpoint. */
class DataDevice : public Device {
 public:
  DataDevice(RingBuffer* receptionBuffer, RingBuffer* emissionBuffer,
             const char* serialNumber)
      : Device(&m_cdcInterface),
        m_receptionBuffer(receptionBuffer),
        m_emissionBuffer(emissionBuffer),
        m_cdcInterface(&m_ep0),
        m_serialNumberStringDescriptor(serialNumber),
        m_configurationValue(0),
        m_configured(false),
        m_inTransferPending(false),
        m_outArmed(false),
        m_activity(false),
        m_justReset(false) {}

  /* Services the control endpoint and the bulk endpoints. Returns true if
   * bytes went through a bulk endpoint. The work done per call is bounded. */
  bool poll();
  bool isConfigured() const { return m_configured; }
  bool hostOpenedPort() const { return m_cdcInterface.hostOpenedPort(); }
  /* True after a poll that handled a USB reset: the device was brought back
   * to the state of a device that was never enumerated. */
  bool justReset() const { return m_justReset; }
  bool transferInProgress() const { return m_inTransferPending; }
  /* The device was detached: the host has to enumerate it again. */
  void didDetach();

 protected:
  Descriptor* descriptor(uint8_t type, uint8_t index) override;
  void setActiveConfiguration(uint8_t configurationIndex) override;
  uint8_t getActiveConfiguration() override { return m_configurationValue; }
  Interface* interfaceAtIndex(uint8_t index) override;
  void processOUTPacket(uint8_t endpoint, const uint8_t* bytes,
                        uint16_t byteCount) override;
  void leave(uint32_t) override {}
  /* Only the DFU device leaves DFU. */

 private:
  // USB Endpoint Types
  enum class EndpointType : uint8_t {
    Control = 0,
    Isochronous = 1,
    Bulk = 2,
    Interrupt = 3,
  };

  void didReset();
  void setupEndpoints();
  void flushInFifo();
  void serviceEndpoints();
  void sendSomeData();

  constexpr static uint8_t k_bConfigurationValue = 1;
  constexpr static uint16_t k_packetSize = k_dataEndpointPacketSize;
  /* Up to three packets are written at once in the Tx FIFO of the bulk IN
   * endpoint, so that the host gets 192 bytes per poll at most. */
  constexpr static uint16_t k_inTransferMaxSize = 3 * k_packetSize;
  /* The Rx FIFO is 128 words deep and the Tx FIFO of endpoint 0 starts there
   * and is 16 words deep (see Endpoint0::setup). The Tx FIFO of the bulk IN
   * endpoint comes next: 48 of its 64 words can be filled at once. The sizes
   * are in 32-bit words. */
  constexpr static uint16_t k_inFifoStartAddress = 128 + 16;
  constexpr static uint16_t k_inFifoDepth = 64;
  /* At most so many Rx FIFO entries or control requests are handled by one
   * poll, so that it never holds the user interface for long. */
  constexpr static int k_maxPollIterations = 8;
  /* The waits on the core are bounded: it answers within a few cycles. */
  constexpr static int k_maxWaitIterations = 10000;

  RingBuffer* m_receptionBuffer;
  RingBuffer* m_emissionBuffer;
  CDCInterface m_cdcInterface;
  StringDescriptor m_serialNumberStringDescriptor;
  uint8_t m_configurationValue;
  bool m_configured;
  bool m_inTransferPending;
  bool m_outArmed;
  bool m_activity;
  bool m_justReset;
};

}  // namespace USB
}  // namespace Device
}  // namespace Ion
