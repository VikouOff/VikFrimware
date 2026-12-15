/* Stage 0 open-source N0120 bootloader (STM32H730, 512 KiB internal flash at 0x08000000).
 * - Vectors + Vik bootloader header at 0x08000000
 * - Full STM32H730 N0120 board bring-up (RCC/PLL, PWR, FMC, OCTOSPI1, USB)
 * - Clean-room USB DFU rescue mode on 6+RESET or invalid slots
 * - PCB version word at 0x0807FA00 and 13-entry Epsilon trampoline table at 0x0807FC00. */
MEMORY {
  IFLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
  SRAM   (rwx) : ORIGIN = 0x2403C000, LENGTH = 16K
}

ENTRY(stage0_reset)

SECTIONS {
  .vectors 0x08000000 : {
    KEEP(*(.vectors))
  } >IFLASH

  .vik_boot_header 0x08000100 : {
    KEEP(*(.vik_boot_header))
  } >IFLASH

  .text : {
    *(.text .text.*)
    *(.rodata .rodata.*)
  } >IFLASH

  _s0_data_load = LOADADDR(.data);
  .data : {
    _s0_data_start = .;
    *(.data .data.*)
    _s0_data_end = .;
  } >SRAM AT>IFLASH

  .bss (NOLOAD) : {
    _s0_bss_start = .;
    *(.bss .bss.* COMMON)
    _s0_bss_end = .;
  } >SRAM

  _s0_stack_top = ORIGIN(SRAM) + LENGTH(SRAM) - 8;

  .pcb_version 0x0807FA00 : {
    KEEP(*(.pcb_version))
  } >IFLASH

  .trampoline 0x0807FC00 : {
    KEEP(*(.trampoline))
  } >IFLASH

  /DISCARD/ : {
    *(.ARM.exidx*) *(.ARM.extab*) *(.comment)
  }
}
