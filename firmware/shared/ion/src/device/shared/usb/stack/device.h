#pragma once

#include "descriptor/descriptor.h"
#include "endpoint0.h"
#include "interface.h"
#include "request_recipient.h"
#include "setup_packet.h"

namespace Ion {
namespace Device {
namespace USB {

// We only handle control transfers, on EP0. The devices that declare other
// OUT endpoints receive their packets through Device::poll as well.
class Device : public RequestRecipient {
 public:
  Device(Interface* interface)
      : RequestRecipient(&m_ep0),
        m_ep0(this, interface),
        m_resetOnDisconnect(false),
        m_softDisconnect(false),
        m_addressToSet(0) {}
  void flushFIFOs();
  void poll();
  bool isSoftDisconnected() const;
  void detach();
  virtual void leave(uint32_t leaveAddress) = 0;
  bool resetOnDisconnect() { return m_resetOnDisconnect; }
  void setResetOnDisconnect(bool reset) { m_resetOnDisconnect = reset; }

 protected:
  virtual Descriptor* descriptor(uint8_t type, uint8_t index) = 0;
  virtual void setActiveConfiguration(uint8_t configurationIndex) = 0;
  virtual uint8_t getActiveConfiguration() = 0;
  /* The interface in charge of the requests addressed to the interface with
   * this index. A device with a single interface answers all of them, whatever
   * the index. */
  virtual Interface* interfaceAtIndex(uint8_t index);
  /* Data packet received on an OUT endpoint other than 0. The default
   * implementation drops it. */
  virtual void processOUTPacket(uint8_t endpoint, const uint8_t* bytes,
                                uint16_t byteCount);
  bool processSetupInRequest(SetupPacket* request, uint8_t* transferBuffer,
                             uint16_t* transferBufferLength,
                             uint16_t transferBufferMaxLength) override;
  void idleCallback(SetupPacket* request) override;
  Endpoint0 m_ep0;

 private:
  // It picks the interface in charge of the request it dispatches.
  friend class Endpoint0;

  // USB Standard Device Request Codes
  enum class Request {
    GetStatus = 0,
    ClearFeature = 1,
    SetFeature = 3,
    SetAddress = 5,
    GetDescriptor = 6,
    SetDescriptor = 7,
    GetConfiguration = 8,
    SetConfiguration = 9,
  };

  enum class TransactionType { Setup, In, Out };

  void setAddress(uint8_t address);
  bool getStatus(uint8_t* transferBuffer, uint16_t* transferBufferLength,
                 uint16_t transferBufferMaxLength);
  bool getDescriptor(SetupPacket* request, uint8_t* transferBuffer,
                     uint16_t* transferBufferLength,
                     uint16_t transferBufferMaxLength);
  bool getConfiguration(uint8_t* transferBuffer,
                        uint16_t* transferBufferLength);
  bool setConfiguration(SetupPacket* request);

  bool m_resetOnDisconnect;
  bool m_softDisconnect;
  uint8_t m_addressToSet;
};

}  // namespace USB
}  // namespace Device
}  // namespace Ion
