#include <assert.h>
#include <config/board.h>
#include <ion/external_apps.h>
#include <ion/reset.h>
#include <shared/drivers/flash_write_with_interruptions.h>

#include "board.h"

#ifndef EXTERNAL_APPS_API_LEVEL
#error This file expects EXTERNAL_APPS_API_LEVEL to be defined
#endif

extern "C" {
extern uint8_t _external_apps_flash_start;
extern uint8_t _external_apps_flash_end;
}

namespace Ion {
namespace ExternalApps {

constexpr static uint32_t k_magic = 0xDEC0BEBA;

bool appAtAddress(uint8_t* address) {
  return *reinterpret_cast<uint32_t*>(address) == k_magic;
}

/* Cooki: the other slot extends the section of the external apps, as a second zone: all of it but its first 64 KiB,
 * where the kernel of a software living there would start. Left blank, they keep that slot from ever being taken for
 * a system. The kernel lets the software erase and write the other slot while its clearance level is NumWorks or
 * NumWorksAndThirdPartyApps. */

uint8_t* otherSlot() {
  return reinterpret_cast<uint8_t*>(
      (reinterpret_cast<uint32_t>(&_external_apps_flash_start) <
       Ion::Device::Board::Config::SlotBOrigin)
          ? Ion::Device::Board::Config::SlotBOrigin
          : Ion::Device::Board::Config::ExternalFlashOrigin);
}

uint8_t* otherSlotAppsStart() {
  return otherSlot() + Ion::Device::Board::Config::KernelLength;
}

uint8_t* otherSlotAppsEnd() {
  return otherSlot() + Ion::Device::Board::Config::SlotBOffset;
}

bool inOtherSlotZone(const uint8_t* address) {
  return address >= otherSlotAppsStart() && address < otherSlotAppsEnd();
}

App::App(uint8_t* a) : m_startAddress(a) {
  assert(appAtAddress(m_startAddress));
}

bool addressWithinExternalAppsSection(const uint8_t* address) {
  return (address >= &_external_apps_flash_start &&
          address < &_external_apps_flash_end) ||
         inOtherSlotZone(address);
}

uint32_t App::appInfo(AppInfo info) const {
  return reinterpret_cast<uint32_t*>(
      m_startAddress)[static_cast<uint8_t>(info)];
}

uint8_t* App::appInfoToAddress(AppInfo info) const {
  assert(info == AppInfo::NameAddress || info == AppInfo::IconAddress ||
         info == AppInfo::EntryPointAddress);
  uint8_t* address = m_startAddress + appInfo(info);
  // Check that address is in authorized memory
  return addressWithinExternalAppsSection(address) ? address : nullptr;
}

const uint32_t App::APILevel() const { return appInfo(AppInfo::APILevel); }

const char* App::name() const {
  const char* n =
      reinterpret_cast<const char*>(appInfoToAddress(AppInfo::NameAddress));
  if (n == nullptr) {
    return nullptr;
  }
  // Check that all name is within authorized memory
  const char* c = n;
  while (*c != 0) {
    if (!addressWithinExternalAppsSection(
            reinterpret_cast<const uint8_t*>(c++))) {
      return nullptr;
    }
  }
  return n;
}

uint32_t App::iconSize() const {
  uint32_t size = appInfo(AppInfo::IconSize);
  const uint8_t* data = iconData();
  if (data == nullptr || !addressWithinExternalAppsSection(data + size - 1)) {
    return 0;
  }
  return size;
}

const uint8_t* App::iconData() const {
  // TODO: Add check on decompression?
  return reinterpret_cast<const uint8_t*>(
      appInfoToAddress(AppInfo::IconAddress));
}

void* App::entryPoint() const {
  if (APILevel() != EXTERNAL_APPS_API_LEVEL) {
    return nullptr;
  }
  /* As stated in ARM Cortex guide generic user guide: Bit[0] of any address
   * you write to the PC with a BX, BLX, LDM, LDR, or POP instruction must be
   * 1 for correct execution, because this bit indicates the required
   * instruction set, and the Cortex-M7 processor only supports Thumb
   * instructions.
   */
  return reinterpret_cast<void*>(
      reinterpret_cast<uint32_t>(appInfoToAddress(AppInfo::EntryPointAddress)) |
      0x1);
}

uint32_t App::size() const { return appInfo(AppInfo::AppSize); }

void App::eraseMagicCode() {
  assert(appAtAddress(m_startAddress));
  uint8_t value = 0x00;
  Ion::Device::Flash::WriteMemoryWithInterruptions(
      m_startAddress, reinterpret_cast<uint8_t*>(&value), sizeof(value), true);
}

uint8_t* nextSectorAlignedAddress(uint8_t* address) {
  // Trick to return address if it was already aligned
  address -= 1;
  // Find previous aligned address
  address = reinterpret_cast<uint8_t*>(
      reinterpret_cast<uint32_t>(address) &
      ~(Ion::Device::Board::Config::ExternalAppsSectorUnit - 1));
  address += Ion::Device::Board::Config::ExternalAppsSectorUnit;
  return address;
}

/* An app taken out by eraseMagicCode: its first byte zeroed, the rest of its
 * header kept, so that the apps after it are still found. */
bool deletedAppAtAddress(uint8_t* address) {
  const uint32_t* header = reinterpret_cast<uint32_t*>(address);
  return header[0] == (k_magic & ~0xFFu) && header[7] == k_magic;
}

/* The first app at [address] or after it in the zone [start, end), past the
 * apps taken out. */
uint8_t* appFrom(uint8_t* address, uint8_t* start, uint8_t* end) {
  while (address >= start && address + App::k_minAppSize <= end) {
    if (appAtAddress(address)) {
      return address;
    }
    if (!deletedAppAtAddress(address)) {
      return nullptr;
    }
    uint32_t size = reinterpret_cast<uint32_t*>(address)[6];
    if (size < App::k_minAppSize ||
        size > static_cast<uint32_t>(end - address)) {
      return nullptr;
    }
    address = nextSectorAlignedAddress(address + size);
  }
  return nullptr;
}

AppIterator& AppIterator::operator++() {
  bool inOtherSlot = inOtherSlotZone(m_currentAddress);
  uint8_t* end = inOtherSlot ? otherSlotAppsEnd() : &_external_apps_flash_end;
  uint8_t* start =
      inOtherSlot ? otherSlotAppsStart() : &_external_apps_flash_start;
  uint32_t size = App(m_currentAddress).size();
  uint8_t* next =
      size <= static_cast<uint32_t>(end - m_currentAddress)
          ? appFrom(nextSectorAlignedAddress(m_currentAddress + size), start,
                    end)
          : nullptr;
  if (next == nullptr && !inOtherSlot) {
    // The chain of the first zone ends: the other slot may hold another one.
    next = appFrom(otherSlotAppsStart(), otherSlotAppsStart(),
                   otherSlotAppsEnd());
  }
  m_currentAddress = next;
  return *this;
}

bool hideExternalApps(bool isExamModeActive) { return isExamModeActive; }

AppIterator Apps::begin() const {
  uint8_t* storageStart = &_external_apps_flash_start;
  assert(nextSectorAlignedAddress(storageStart) == storageStart);
  if (m_isExamModeActive) {
    return end();
  }
  uint8_t* first =
      appFrom(storageStart, storageStart, &_external_apps_flash_end);
  if (first == nullptr) {
    // The apps of the other slot follow those of this zone, even when it holds none.
    first = appFrom(otherSlotAppsStart(), otherSlotAppsStart(),
                    otherSlotAppsEnd());
  }
  return AppIterator(first);
}

bool zone(int index, const uint8_t** start, const uint8_t** end) {
  if (index == 0) {
    *start = &_external_apps_flash_start;
    *end = &_external_apps_flash_end;
    return true;
  }
  *start = otherSlotAppsStart();
  *end = otherSlotAppsEnd();
  /* A software in the other slot has the header of its userland 128 KiB in.
   * Its kernel, before, must not be read: the MPU guards the first 64 KiB of
   * the flash, and a read there resets the calculator. */
  constexpr uint32_t k_userlandMagic = 0xDEC0EDFE;
  return *reinterpret_cast<uint32_t*>(
             otherSlot() + 2 * Ion::Device::Board::Config::KernelLength) !=
         k_userlandMagic;
}

int numberOfApps(bool isExamModeActive) {
  int counter = 0;
  for (App a : Apps(isExamModeActive)) {
    assert(!hideExternalApps(isExamModeActive));
    (void)a;
    counter++;
  }
  return counter;
}

void deleteApps(bool isExamModeActive, bool keepAfterCrash) {
  if (keepAfterCrash &&
      Ion::Reset::lastResetType() == Ion::Reset::ResetType::Software) {
    /* Keep external apps after a software crash.
     * A voluntary software reset (from the settings menu) calls with
     * keepAfterCrash = false. */
    return;
  }
  for (App a : Apps(isExamModeActive)) {
    assert(!hideExternalApps(isExamModeActive));
    a.eraseMagicCode();
  }
}

bool allowThirdParty() { return true; }

void updateClearanceLevel(bool isExamModeActive) {
  if (numberOfApps(isExamModeActive) > 0) {
    Device::Board::updateClearanceLevelForExternalApps();  // Display pop-up
  }
}

}  // namespace ExternalApps
}  // namespace Ion
