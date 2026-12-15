/* Vik kernel, slot B: 0x90400000-0x90410000 in the external flash (the
 * userland follows at 0x90420000). RAM: DTCM for data, bss and the main
 * stack; ITCM for the code that runs while the flash is not mapped. The
 * userland owns the AXI SRAM (0x24000000-0x2403F000). */
MEMORY {
  FLASH (rx) : ORIGIN = 0x90400000, LENGTH = 64K
  ITCM (rwx) : ORIGIN = 0x00000400, LENGTH = 63K
  DTCM (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}

_main_stack_top = ORIGIN(DTCM) + 0x1FC00;  /* crash record above it */
ENTRY(Reset_Handler)

SECTIONS {
  .kernel_header : {
    _kernel_start = .;
    KEEP(*(.kernel_header))
    KEEP(*(.boot_vector))
  } >FLASH

  .isr_vector : {
    . = ALIGN(1024);
    KEEP(*(.isr_vector))
  } >FLASH

  .text : {
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
    __init_array_start = .;
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array))
    __init_array_end = .;
  } >FLASH

  .ramfunc : {
    . = ALIGN(4);
    _ramfunc_start = .;
    *(.ramfunc .ramfunc.*)
    . = ALIGN(4);
    _ramfunc_end = .;
  } >ITCM AT>FLASH
  _ramfunc_load = LOADADDR(.ramfunc);

  .data : {
    . = ALIGN(4);
    _data_start = .;
    *(.data .data.*)
    . = ALIGN(4);
    _data_end = .;
  } >DTCM AT>FLASH
  _data_load = LOADADDR(.data);
  _kernel_end = LOADADDR(.data) + SIZEOF(.data);

  .bss (NOLOAD) : {
    . = ALIGN(4);
    _bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    _bss_end = .;
  } >DTCM

  .noinit (NOLOAD) : {
    . = ORIGIN(DTCM) + 0x1FC00;
    *(.noinit)
  } >DTCM

  /DISCARD/ : {
    *(.ARM.exidx*) *(.ARM.extab*)
  }
}
ASSERT(_kernel_end <= ORIGIN(FLASH) + LENGTH(FLASH), "kernel larger than its 64 KiB sector")
ASSERT(_bss_end <= ORIGIN(DTCM) + 0x1F000, "kernel RAM runs into the main stack")
