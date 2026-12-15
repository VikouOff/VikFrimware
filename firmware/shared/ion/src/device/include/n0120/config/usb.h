#pragma once

namespace Ion {
namespace Device {
namespace USB {
namespace Config {

constexpr static int BCDDevice = 0x0120;
constexpr static int PID = 0xA291;
/* Device of the data mode: a CDC-ACM serial port, without the DFU interface.
 * Its product id differs, so that the DFU tools leave it alone. */
constexpr static int DataPID = 0xCDC0;
constexpr static const char ProductString[] = "NumWorks Calculator";

}  // namespace Config
}  // namespace USB
}  // namespace Device
}  // namespace Ion
