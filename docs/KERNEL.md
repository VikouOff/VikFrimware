# How the Vik kernel works

The kernel lives in Slot B at `0x90400000` (one 64 KiB sector) and is started by the bootloader. It brings
the hardware up, then starts the userland at `0x90420000` and serves its system calls (SVC).

## Boot
- Header at `0x90400000`: magic `0xDEC00DF0`, version `26.4.2`, `securityLevel = 2`.
- `0x90400020`: entry used by the bootloader (`{stack, Reset_Entry}`). `Reset_Entry` ([handlers.S](../kernel/handlers.S))
  turns the MPU and SysTick off before touching the stack, then moves to DTCM.
- `0x90400400`: full vector table (also used by the clean-room `stage0.c` bootloader for simulators/SWD boards).
- Slot info for USB tools at `0x24000000`.

## Hardware ([board.cpp](../kernel/board.cpp))
- **Clocks:** PLL1 540 MHz CPU, PLL2 100 MHz for the external flash, HSI48 for USB.
- **Screen:** ST7789V on FMC bank 1. Reading the screen back (`pullRect`, used to draw text over the
  wallpaper) is auto-detected at boot: the real panel returns 18-bit pixels, simulators 16-bit. The probe
  pixel is blue (`0x001F`): red reads back the same in both formats and fooled the detection.
- **Keypad:** 9 rows (GPIOA, driven low) × 6 columns (GPIOC, pull-ups). Each row settles 5 µs before it is
  read, and matrix positions without a key are masked: otherwise a ghost key with a higher index wins
  over the real one (arrow keys acted as Down/Home). `PWR_WKUPEPR` is cleared first: PA0 (the row of
  Home and On/Off) is also the WKUP1 pin and can't be driven while that is enabled.
- **Sleep (On/Off):** STM32H7 Stop mode, woken by EXTI11 (PC11, the On/Off column). Stop lowers the
  core voltage and stops the PLLs, so the wake-up code runs from ITCM (the external flash can't be read
  until its clock is back): it restores the voltage scale, waits for VOSRDY, then restarts the PLLs and
  goes back to 540 MHz.
- **Battery:** VREFBUF + ADC1_IN9 (PB0), charger on PC10.
- **Flash writes** ([flash.cpp](../kernel/flash.cpp)): run from ITCM, leave memory-mapped mode, erase/program
  the W25Q64 over OCTOSPI, go back to quad read and clean the caches.

## Testing in a simulator
`kernel/keytest.py` holds each of the 46 keys in an N0120 QEMU simulator and checks the kernel sees
exactly that key. `kernel/mkflash.py` builds an 8 MiB flash image (kernel + userland only) for it.
