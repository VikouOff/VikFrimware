#include <ion/crc.h>
#include <ion/storage/file_system.h>
#include <string.h>

#if PLATFORM_DEVICE
#include <shared/drivers/flash_information.h>
#include <shared/drivers/flash_write_with_interruptions.h>
extern "C" char _external_apps_flash_end;
#else
#include <stdio.h>
#include <stdlib.h>
#endif

namespace Ion {
namespace Storage {

namespace {

struct Header {
  uint32_t magic;
  uint32_t crc;
};
constexpr uint32_t k_copyMagic = 0x5649534B;  // "KSIV"
uint32_t s_savedCrc = 0;

#if PLATFORM_DEVICE
/* The copy lives in its own sector of the external flash: the one before the
 * last of the games' zone. The last one holds the games' saves (Cookie
 * Clicker); the installer leaves both alone. */
constexpr uint32_t k_copySector = 0x10000;
static_assert(sizeof(Header) + FileSystem::k_totalSize <= k_copySector);
uint8_t* copyStart() {
  return reinterpret_cast<uint8_t*>(&_external_apps_flash_end) -
         2 * k_copySector;
}
bool readCopy(Header* header, void* body, size_t size) {
  memcpy(header, copyStart(), sizeof(Header));
  memcpy(body, copyStart() + sizeof(Header), size);
  return true;
}
void writeCopy(const Header& header, const void* body, size_t size) {
  uint8_t* start = copyStart();
  if (!Device::Flash::EraseSectorWithInterruptions(
          Device::Flash::SectorAtAddress(reinterpret_cast<uint32_t>(start)),
          true)) {
    return;
  }
  // The body first: a copy cut off by a power loss has no header, so is ignored
  Device::Flash::WriteMemoryWithInterruptions(
      start + sizeof(Header), static_cast<const uint8_t*>(body), size, true);
  Device::Flash::WriteMemoryWithInterruptions(
      start, reinterpret_cast<const uint8_t*>(&header), sizeof(Header), true);
}
#else
/* The simulator keeps its copy in the file named by VIK_STORAGE_FILE; without
 * it, nothing is read or written, so screenshots stay reproducible. */
bool readCopy(Header* header, void* body, size_t size) {
  const char* path = getenv("VIK_STORAGE_FILE");
  FILE* f = path ? fopen(path, "rb") : nullptr;
  if (!f) {
    return false;
  }
  bool ok = fread(header, sizeof(Header), 1, f) == 1 &&
            fread(body, size, 1, f) == 1;
  fclose(f);
  return ok;
}
void writeCopy(const Header& header, const void* body, size_t size) {
  const char* path = getenv("VIK_STORAGE_FILE");
  FILE* f = path ? fopen(path, "wb") : nullptr;
  if (!f) {
    return;
  }
  fwrite(&header, sizeof(Header), 1, f);
  fwrite(body, size, 1, f);
  fclose(f);
}
#endif

}  // namespace

bool FileSystem::restoreCopy() {
  Header header;
  if (readCopy(&header, m_buffer, k_totalSize) &&
      header.magic == k_copyMagic &&
      header.crc == crc32Byte(reinterpret_cast<uint8_t*>(m_buffer),
                              k_totalSize)) {
    m_lastRecordRetrieved = Record(nullptr);
    m_lastRecordRetrievedPointer = nullptr;
    s_savedCrc = checksum();
    return true;
  }
  // A missing or broken copy leaves an empty storage
  memset(m_buffer, 0, k_totalSize);
  overrideSizeAtPosition(m_buffer, 0);
  s_savedCrc = checksum();
  return false;
}

void FileSystem::saveCopyIfChanged() {
  uint32_t current = checksum();
  if (current == s_savedCrc) {
    return;
  }
  Header header = {k_copyMagic,
                   crc32Byte(reinterpret_cast<uint8_t*>(m_buffer), k_totalSize)};
  writeCopy(header, m_buffer, k_totalSize);
  s_savedCrc = current;
}

}  // namespace Storage
}  // namespace Ion
