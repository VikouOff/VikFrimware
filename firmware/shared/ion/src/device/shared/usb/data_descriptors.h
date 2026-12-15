#pragma once

#include <stdint.h>

namespace Ion {
namespace Device {
namespace USB {

/* Endpoints of the data device. A non-zero IN endpoint and a non-zero OUT
 * endpoint may share a number; they are told apart by their direction. */
enum class DataEndpoint : uint8_t {
  BulkIn = 1,        // addressed as 0x81
  BulkOut = 2,       // addressed as 0x02
  Notification = 3,  // addressed as 0x83
};

constexpr static uint16_t k_dataEndpointPacketSize = 64;

/* The data device is a single CDC-ACM function, which the hosts bind to their
 * driver for USB serial ports:
 *  - interface 0, communication: CDC, ACM, "AT commands V.250", with the
 *    notification endpoint 0x83. The hosts expect this endpoint, the device
 *    never sends anything on it.
 *  - interface 1, CDC data, with the bulk IN endpoint 0x81 (device to host)
 *    and the bulk OUT endpoint 0x02 (host to device).
 * The two interfaces are grouped by an interface association descriptor, as
 * Windows needs it to load one driver for a multi-interface function. */

constexpr static uint8_t k_dataInterfaceCount = 2;
constexpr static uint8_t k_dataCommunicationInterface = 0;
constexpr static uint8_t k_dataDataInterface = 1;

constexpr static uint16_t k_dataDeviceDescriptorLength = 18;
constexpr static uint16_t k_dataBCDUSB = 0x0210;  // As the DFU device
// Miscellaneous device whose functions are grouped by interface association descriptors
constexpr static uint8_t k_dataDeviceClass = 0xEF;
constexpr static uint8_t k_dataDeviceSubClass = 0x02;
constexpr static uint8_t k_dataDeviceProtocol = 0x01;
constexpr static uint8_t k_dataManufacturerString = 1;
constexpr static uint8_t k_dataProductString = 2;
constexpr static uint8_t k_dataSerialNumberString = 3;

/* Configuration descriptor as the host reads it, interface descriptors
 * included. epsilon/tests/usb_data checks its structure. */
constexpr static uint8_t k_dataConfigurationDescriptor[] = {
    // 0x00: configuration
    0x09,        // bLength
    0x02,        // bDescriptorType: CONFIGURATION
    0x4B, 0x00,  // wTotalLength: 75 bytes
    0x02,        // bNumInterfaces
    0x01,        // bConfigurationValue
    0x00,        // iConfiguration: no string descriptor
    0x80,        // bmAttributes: bus powered
    0x32,        // bMaxPower: 100 mA, as the DFU device
    // 0x09: interface association
    0x08,        // bLength
    0x0B,        // bDescriptorType: IAD
    0x02,        // bFunctionClass: CDC
    0x02,        // bFunctionSubClass: ACM
    0x01,        // bFunctionProtocol: AT commands V.250
    k_dataCommunicationInterface,  // bFirstInterface
    k_dataInterfaceCount,          // bInterfaceCount
    0x00,        // iFunction: no string descriptor
    // 0x11: communication interface
    0x09,        // bLength
    0x04,        // bDescriptorType: INTERFACE
    k_dataCommunicationInterface,  // bInterfaceNumber
    0x00,        // bAlternateSetting
    0x01,        // bNumEndpoints
    0x02,        // bInterfaceClass: CDC
    0x02,        // bInterfaceSubClass: ACM
    0x01,        // bInterfaceProtocol: AT commands V.250
    0x00,        // iInterface: no string descriptor
    // 0x1A: CDC header functional descriptor
    0x05,        // bLength
    0x24,        // bDescriptorType: CS_INTERFACE
    0x00,        // bDescriptorSubtype: HEADER
    0x10, 0x01,  // bcdCDC: 1.10
    // 0x1F: CDC call management functional descriptor
    0x05,        // bLength
    0x24,        // bDescriptorType: CS_INTERFACE
    0x01,        // bDescriptorSubtype: CALL MANAGEMENT
    0x00,        // bmCapabilities: no call management
    k_dataDataInterface,  // bDataInterface
    // 0x24: CDC ACM functional descriptor
    0x04,        // bLength
    0x24,        // bDescriptorType: CS_INTERFACE
    0x02,        // bDescriptorSubtype: ACM
    0x02,        // bmCapabilities: line coding, control line state and serial state; no break, no network connection
    // 0x28: CDC union functional descriptor
    0x05,        // bLength
    0x24,        // bDescriptorType: CS_INTERFACE
    0x06,        // bDescriptorSubtype: UNION
    k_dataCommunicationInterface,  // bControlInterface: master
    k_dataDataInterface,           // bSubordinateInterface: slave
    // 0x2D: notification endpoint
    0x07,        // bLength
    0x05,        // bDescriptorType: ENDPOINT
    0x80 | (uint8_t)DataEndpoint::Notification,  // bEndpointAddress: endpoint 3 IN
    0x03,        // bmAttributes: interrupt
    k_dataEndpointPacketSize, 0x00,  // wMaxPacketSize
    0x10,        // bInterval
    // 0x34: data interface
    0x09,        // bLength
    0x04,        // bDescriptorType: INTERFACE
    k_dataDataInterface,  // bInterfaceNumber
    0x00,        // bAlternateSetting
    0x02,        // bNumEndpoints
    0x0A,        // bInterfaceClass: CDC data
    0x00,        // bInterfaceSubClass: none
    0x00,        // bInterfaceProtocol: none
    0x00,        // iInterface: no string descriptor
    // 0x3D: bulk IN endpoint, device to host
    0x07,        // bLength
    0x05,        // bDescriptorType: ENDPOINT
    0x80 | (uint8_t)DataEndpoint::BulkIn,  // bEndpointAddress: endpoint 1 IN
    0x02,        // bmAttributes: bulk
    k_dataEndpointPacketSize, 0x00,  // wMaxPacketSize
    0x00,        // bInterval: none for a bulk endpoint
    // 0x44: bulk OUT endpoint, host to device
    0x07,        // bLength
    0x05,        // bDescriptorType: ENDPOINT
    (uint8_t)DataEndpoint::BulkOut,  // bEndpointAddress: endpoint 2 OUT
    0x02,        // bmAttributes: bulk
    k_dataEndpointPacketSize, 0x00,  // wMaxPacketSize
    0x00,        // bInterval: none for a bulk endpoint
};

}  // namespace USB
}  // namespace Device
}  // namespace Ion
