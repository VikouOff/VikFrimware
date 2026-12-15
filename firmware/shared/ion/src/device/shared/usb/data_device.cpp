#include <shared/regs/otg.h>
#include <string.h>

#include "data_device.h"

namespace Ion {
namespace Device {
namespace USB {

using namespace Regs;

constexpr static uint8_t k_deviceDescriptorType = 0x01;
constexpr static uint8_t k_configurationDescriptorType = 0x02;
constexpr static uint8_t k_stringDescriptorType = 0x03;

constexpr static DeviceDescriptor k_deviceDescriptor(
    k_dataBCDUSB,
    k_dataDeviceClass,
    k_dataDeviceSubClass,
    k_dataDeviceProtocol,
    64,  // bMaxPacketSize0: Maximum packet size for endpoint 0
    0x0483,  // idVendor: STMicroelectronics, as the DFU device
    Config::DataPID,  // idProduct
    Config::BCDDevice,  // bcdDevice: Device Release Number
    k_dataManufacturerString,  // iManufacturer
    k_dataProductString,  // iProduct
    k_dataSerialNumberString,  // iSerialNumber
    1);  // bNumConfigurations

constexpr static StaticDescriptor k_configurationDescriptor(
    k_dataConfigurationDescriptor, sizeof(k_dataConfigurationDescriptor));

constexpr static LanguageIDStringDescriptor k_languageStringDescriptor;
constexpr static StringDescriptor k_manufacturerStringDescriptor("NumWorks");
constexpr static StringDescriptor k_productStringDescriptor(
    Config::ProductString);

/* The descriptors that descriptor() returns. The serial number, which
 * depends on the device, is handled apart. */
constexpr static const Descriptor* const k_descriptors[] = {
    &k_deviceDescriptor,              // Type = Device, Index = 0
    &k_configurationDescriptor,       // Type = Configuration, Index = 0
    &k_languageStringDescriptor,      // Type = String, Index = 0
    &k_manufacturerStringDescriptor,  // Type = String, Index = 1
    &k_productStringDescriptor,       // Type = String, Index = 2
};

void CDCInterface::wholeDataReceivedCallback(SetupPacket* request,
                                             uint8_t* transferBuffer,
                                             uint16_t* transferBufferLength) {
  if (request->bRequest() == (uint8_t)CDCRequest::SetLineCoding &&
      *transferBufferLength == k_lineCodingSize) {
    memcpy(m_lineCoding, transferBuffer, k_lineCodingSize);
  }
}

bool CDCInterface::processSetupInRequest(SetupPacket* request,
                                         uint8_t* transferBuffer,
                                         uint16_t* transferBufferLength,
                                         uint16_t transferBufferMaxLength) {
  if (Interface::processSetupInRequest(request, transferBuffer,
                                       transferBufferLength,
                                       transferBufferMaxLength)) {
    return true;
  }
  if (request->requestType() != SetupPacket::RequestType::Class) {
    return false;
  }
  switch (request->bRequest()) {
    case (uint8_t)CDCRequest::SetLineCoding:
      // The line coding comes in the data stage of the request.
      return true;
    case (uint8_t)CDCRequest::GetLineCoding:
      if (transferBufferMaxLength < k_lineCodingSize) {
        return false;
      }
      memcpy(transferBuffer, m_lineCoding, k_lineCodingSize);
      *transferBufferLength = k_lineCodingSize;
      return true;
    case (uint8_t)CDCRequest::SetControlLineState:
      // Bit 0 of wValue is DTR, which a program raises when it opens the port.
      m_dtr = request->wValue() & 0x01;
      return true;
  }
  return false;
}

Descriptor* DataDevice::descriptor(uint8_t type, uint8_t index) {
  int typeCount = 0;
  for (const Descriptor* descriptor : k_descriptors) {
    if (descriptor->type() != type) {
      continue;
    }
    if (typeCount == index) {
      // copy() does not change the descriptor.
      return const_cast<Descriptor*>(descriptor);
    }
    typeCount++;
  }
  if (type == k_stringDescriptorType && index == k_dataSerialNumberString) {
    return &m_serialNumberStringDescriptor;
  }
  return nullptr;
}

Interface* DataDevice::interfaceAtIndex(uint8_t index) {
  return index < k_dataInterfaceCount ? &m_cdcInterface : nullptr;
}

void DataDevice::setActiveConfiguration(uint8_t configurationIndex) {
  m_configurationValue = configurationIndex;
  m_configured = configurationIndex == k_bConfigurationValue;
  m_inTransferPending = false;
  m_outArmed = false;
  if (m_configured) {
    setupEndpoints();
  }
}

bool DataDevice::poll() {
  m_justReset = OTG.GINTSTS()->getENUMDNE();
  if (m_justReset) {
    didReset();
  }
  m_activity = false;
  for (int budget = k_maxPollIterations;; budget--) {
    // The control endpoint, and the reset that Device::poll handles.
    Device::poll();
    serviceEndpoints();
    if (budget <= 0 || !OTG.GINTSTS()->getRXFLVL()) {
      break;
    }
  }
  return m_activity;
}

void DataDevice::didDetach() {
  /* Whatever transfer was going on is over: the host will have to enumerate
   * the device again before talking to it. */
  m_configurationValue = 0;
  m_configured = false;
  m_inTransferPending = false;
  m_outArmed = false;
  m_cdcInterface.forgetHost();
}

void DataDevice::didReset() {
  // A USB reset begins an enumeration: nothing of the previous one is left.
  didDetach();
  m_receptionBuffer->reset();
  m_emissionBuffer->reset();
}

void DataDevice::flushInFifo() {
  // Set IN endpoint NAK, and wait for the core to take it into account
  OTG.DIEPCTL1()->setSNAK(true);
  for (int i = 0; i < k_maxWaitIterations && !OTG.DIEPINT(1)->getINEPNE() &&
                   !OTG.GOTGINT()->getSEDET();
       i++) {
  }
  // Wait for AHB idle
  for (int i = 0; i < k_maxWaitIterations && !OTG.GRSTCTL()->getAHBIDL();
       i++) {
  }
  // Flush the Tx FIFO of the bulk IN endpoint
  class OTG::GRSTCTL grstctl(OTG.GRSTCTL()->get());
  grstctl.setTXFNUM((uint8_t)DataEndpoint::BulkIn);
  OTG.GRSTCTL()->set(grstctl);
  OTG.GRSTCTL()->setTXFFLSH(true);
  OTG.DIEPTSIZ1()->set(0);
  // Wait for the flush
  for (int i = 0; i < k_maxWaitIterations && OTG.GRSTCTL()->getTXFFLSH();
       i++) {
  }
}

void DataDevice::setupEndpoints() {
  // The Tx FIFO of the bulk IN endpoint
  class OTG::DIEPTXF dieptxf(0);
  dieptxf.setINEPTXFSA(k_inFifoStartAddress);
  dieptxf.setINEPTXFD(k_inFifoDepth);
  OTG.DIEPTXF()->set(dieptxf);
  // A previous enumeration may have left packets in it
  flushInFifo();

  /* The endpoints are made active, not enabled: an active endpoint that is
   * not enabled answers NAK. Each is enabled once a transfer is programmed in
   * it (enabled with nothing programmed, the core may answer the next token
   * with an empty packet, and a transfer size must not change while its
   * endpoint is enabled). */
  OTG.DIEPTSIZ1()->set(0);
  class OTG::DIEPCTL inEndpoint(0);
  inEndpoint.setMPSIZ(k_packetSize);
  inEndpoint.setUSBACTEP(true);
  inEndpoint.setEPTYPE((uint8_t)EndpointType::Bulk);
  inEndpoint.setTXFNUM((uint8_t)DataEndpoint::BulkIn);
  inEndpoint.setSD0PID_SEVNFRM(true);  // DATA0
  inEndpoint.setSNAK(true);
  OTG.DIEPCTL1()->set(inEndpoint);

  // The notification endpoint never sends anything: the host gets NAK.
  class OTG::DIEPCTL notificationEndpoint(0);
  notificationEndpoint.setMPSIZ(k_packetSize);
  notificationEndpoint.setUSBACTEP(true);
  notificationEndpoint.setEPTYPE((uint8_t)EndpointType::Interrupt);
  notificationEndpoint.setSNAK(true);
  OTG.DIEPCTL3()->set(notificationEndpoint);

  OTG.DOEPTSIZ2()->set(0);
  class OTG::DOEPCTL outEndpoint(0);
  outEndpoint.setMPSIZ(k_packetSize);
  outEndpoint.setUSBACTEP(true);
  outEndpoint.setEPTYPE((uint8_t)EndpointType::Bulk);
  outEndpoint.setSD0PID_SEVNFRM(true);  // DATA0
  outEndpoint.setSNAK(true);
  OTG.DOEPCTL2()->set(outEndpoint);
}

void DataDevice::serviceEndpoints() {
  if (!m_configured) {
    return;
  }
  /* OUT endpoint: the transfer ends with its first packet, so that a short
   * packet does not wait for the following ones. The endpoint is armed again
   * only when the reception buffer can take a whole packet: otherwise the
   * core answers NAK, which paces the host. */
  if (!m_outArmed && m_receptionBuffer->writable() >= k_packetSize) {
    class OTG::DOEPTSIZ doeptsiz(0);
    doeptsiz.setPKTCNT(1);
    doeptsiz.setXFRSIZ(k_packetSize);
    OTG.DOEPTSIZ2()->set(doeptsiz);
    class OTG::DOEPCTL outEndpoint(0);
    outEndpoint.setMPSIZ(k_packetSize);
    outEndpoint.setUSBACTEP(true);
    outEndpoint.setEPTYPE((uint8_t)EndpointType::Bulk);
    outEndpoint.setEPENA(true);
    outEndpoint.setCNAK(true);
    OTG.DOEPCTL2()->set(outEndpoint);
    m_outArmed = true;
  }

  // IN endpoint: the transfer is over once the host took every packet.
  if (m_inTransferPending && OTG.DIEPTSIZ1()->getPKTCNT() == 0) {
    m_inTransferPending = false;
    OTG.DIEPINT(1)->setXFRC(true);
  }
  if (!m_inTransferPending) {
    sendSomeData();
  }
}

void DataDevice::sendSomeData() {
  size_t length = m_emissionBuffer->readable();
  if (length == 0) {
    return;
  }
  if (length > k_inTransferMaxSize) {
    length = k_inTransferMaxSize;
  }
  /* As the reference manual orders it, and as Endpoint0::writePacket does:
   * the transfer size, then the endpoint enabled, then the data in the Tx
   * FIFO, whole (it is deep enough), so that the core sends the packets back
   * to back. */
  uint16_t words = (length + 3) / 4;
  if (OTG.DTXFSTS1()->getTXFSAV() < words) {
    return;
  }
  uint8_t packet[k_inTransferMaxSize];
  length = m_emissionBuffer->read(packet, length);

  class OTG::DIEPTSIZ dieptsiz(0);
  dieptsiz.setPKTCNT((length + k_packetSize - 1) / k_packetSize);
  dieptsiz.setXFRSIZ(length);
  OTG.DIEPTSIZ1()->set(dieptsiz);
  class OTG::DIEPCTL inEndpoint(0);
  inEndpoint.setMPSIZ(k_packetSize);
  inEndpoint.setUSBACTEP(true);
  inEndpoint.setEPTYPE((uint8_t)EndpointType::Bulk);
  inEndpoint.setTXFNUM((uint8_t)DataEndpoint::BulkIn);
  inEndpoint.setEPENA(true);
  inEndpoint.setCNAK(true);
  OTG.DIEPCTL1()->set(inEndpoint);
  // The Tx FIFO is written 32 bits at a time.
  for (size_t i = 0; i < length; i += 4) {
    uint32_t word = 0;
    for (size_t b = 0; b < 4 && i + b < length; b++) {
      word |= (uint32_t)packet[i + b] << (8 * b);
    }
    OTG.DFIFO1()->set(word);
  }
  m_inTransferPending = true;
  m_activity = true;
}

void DataDevice::processOUTPacket(uint8_t endpoint, const uint8_t* bytes,
                                  uint16_t byteCount) {
  if (endpoint != (uint8_t)DataEndpoint::BulkOut || !m_outArmed) {
    // A packet that no transfer was waiting for is dropped.
    return;
  }
  m_outArmed = false;
  // The endpoint was armed only once the buffer had room for a packet.
  m_receptionBuffer->write(bytes, byteCount);
  OTG.DOEPINT(2)->setXFRC(true);
  m_activity = true;
}

}  // namespace USB
}  // namespace Device
}  // namespace Ion
