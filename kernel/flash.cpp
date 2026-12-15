/* External NOR flash (W25Q64JV / AT25SF641) behind OCTOSPI1.
 *
 * While the controller is in indirect mode the memory-mapped window at
 * 0x90000000 is gone, and that is where this kernel, its vector table and the
 * userland execute from. So every routine that leaves memory-mapped mode runs
 * from ITCM (section .ramfunc, copied at boot) with interrupts masked, and the
 * data to program is first copied to RAM. */
#include "kernel.h"
#include "regs.h"

#define RAMFUNC __attribute__((section(".ramfunc"), noinline, used))

namespace {

constexpr uint32_t k_ccrInstruction = 1;                   // IMODE: single line
constexpr uint32_t k_ccrAddress = (1 << 8) | (2 << 12);    // ADMODE single, 24 bits
constexpr uint32_t k_ccrData = 1 << 24;                    // DMODE: single line
constexpr uint32_t k_tcf = 1 << 1;
constexpr uint32_t k_modeIndirectWrite = 0, k_modeIndirectRead = 1u << 28,
                   k_modeMemoryMapped = 3u << 28;

RAMFUNC void invalidateFlashCache(uint32_t startAddr, uint32_t length) {
  asm volatile("dsb; isb");
  SCB_ICIALLU = 0;
  uint32_t addr = startAddr & ~31u;
  uint32_t end = startAddr + length;
  while (addr < end) {
    SCB_DCIMVAC = addr;
    addr += 32u;
  }
  asm volatile("dsb; isb");
}

RAMFUNC void waitTransfer() {
  while (!(OSPI_SR & k_tcf)) {
  }
  OSPI_FCR = k_tcf;
}

RAMFUNC void setMode(uint32_t mode) {
  if ((OSPI_CR & (3u << 28)) == k_modeMemoryMapped && mode != k_modeMemoryMapped) {
    OSPI_CR |= (1u << 1);  // ABORT ongoing memory-mapped prefetch
    while (OSPI_CR & (1u << 1)) {
    }
  }
  while (OSPI_SR & (1 << 5)) {  // BUSY
  }
  OSPI_CR = (OSPI_CR & ~(3u << 28)) | mode | 1;
}

RAMFUNC void command(uint8_t instruction) {
  setMode(k_modeIndirectWrite);
  OSPI_TCR = 0;
  OSPI_CCR = k_ccrInstruction;
  OSPI_IR = instruction;
  waitTransfer();
}

RAMFUNC uint8_t readStatus() {
  setMode(k_modeIndirectRead);
  OSPI_TCR = 0;
  OSPI_CCR = k_ccrInstruction | k_ccrData;
  OSPI_DLR = 0;
  OSPI_IR = 0x05;
  uint8_t s = OSPI_DR8;
  waitTransfer();
  return s;
}

RAMFUNC void waitWhileBusy() {
  while (readStatus() & 1) {
  }
}

RAMFUNC void backToMemoryMapped(uint32_t offset, uint32_t length) {
  setMode(k_modeIndirectWrite);
  OSPI_TCR = 4;
  OSPI_CCR = 0x03032301u;  // 1-line cmd, 4-line 24-bit addr, 4-line 8-bit alt, 4-line data
  OSPI_ABR = 0x00;
  OSPI_IR = 0xEB;  // Quad I/O Fast Read
  setMode(k_modeMemoryMapped);
  invalidateFlashCache(0x90000000u + offset, length);
}

RAMFUNC void ramErase(uint32_t offset, uint32_t size, uint8_t instruction) {
  command(0x06);  // write enable
  setMode(k_modeIndirectWrite);
  OSPI_TCR = 0;
  OSPI_CCR = k_ccrInstruction | k_ccrAddress;
  OSPI_IR = instruction;
  OSPI_AR = offset;
  waitTransfer();
  waitWhileBusy();
  backToMemoryMapped(offset, size);
}

RAMFUNC void ramProgram(uint32_t offset, const uint8_t *data, uint32_t length) {
  command(0x06);
  setMode(k_modeIndirectWrite);
  OSPI_TCR = 0;
  OSPI_CCR = k_ccrInstruction | k_ccrAddress | k_ccrData;
  OSPI_DLR = length - 1;
  OSPI_IR = 0x02;  // page program
  OSPI_AR = offset;
  for (uint32_t i = 0; i < length; i++) {
    OSPI_DR8 = data[i];
  }
  waitTransfer();
  waitWhileBusy();
  backToMemoryMapped(offset, length);
}

constexpr uint32_t k_flashBase = 0x90000000, k_flashSize = 0x800000;
constexpr uint32_t k_pageSize = 256;

bool protectedRange(uint32_t address, uint32_t length) {
  // This kernel's own sector: rewriting it while it runs would brick the boot.
  return address < KERNEL_END && address + length > KERNEL_START;
}

}  // namespace

namespace Flash {

bool eraseSector(int i) {
  uint32_t offset, size;
  uint8_t instruction;
  if (i < 0 || i >= 8 + 1 + 127) {
    return false;
  }
  if (i < 8) {
    offset = i * 0x1000, size = 0x1000, instruction = 0x20;
  } else if (i == 8) {
    offset = 0x8000, size = 0x8000, instruction = 0x52;
  } else {
    offset = (i - 8) * 0x10000, size = 0x10000, instruction = 0xD8;
  }
  if (protectedRange(k_flashBase + offset, size)) {
    return false;
  }
  uint32_t primask = irqSave();
  ramErase(offset, size, instruction);
  irqRestore(primask);
  return true;
}

bool writeMemory(uint8_t *destination, const uint8_t *source, uint32_t length) {
  uint32_t address = reinterpret_cast<uint32_t>(destination);
  if (address < k_flashBase || address + length > k_flashBase + k_flashSize ||
      address + length < address || protectedRange(address, length)) {
    return false;
  }
  static uint8_t buffer[k_pageSize];
  while (length > 0) {
    uint32_t offset = address - k_flashBase;
    uint32_t chunk = k_pageSize - (offset % k_pageSize);
    if (chunk > length) {
      chunk = length;
    }
    // The source may itself be in the flash: read it while it is mapped.
    for (uint32_t i = 0; i < chunk; i++) {
      buffer[i] = source[i];
    }
    uint32_t primask = irqSave();
    ramProgram(offset, buffer, chunk);
    irqRestore(primask);
    address += chunk;
    source += chunk;
    length -= chunk;
  }
  return true;
}

}  // namespace Flash
