# VikBoot (`stage0` / `VIKBOOT1`) — Open-Source N0120 Bootloader

[`kernel/stage0.c`](../kernel/stage0.c) is a clean-room, open-source (MIT) Stage-0 bootloader for the NumWorks N0120 (STM32H730). It contains **no NumWorks code**.

## What it does

- **STM32H730 bring-up:** configures internal flash wait states (`FLASH_ACR`), SMPS/VOS0 + USB33 regulator (`PWR`), 540 MHz PLL1 / 100 MHz PLL2 / 48 MHz HSI48 (`RCC`), GPIOA–E (keypad, FMC LCD, OCTOSPI1, backlight, board rails), FMC Bank 1, and OCTOSPI1 W25Q64JV Quad I/O Fast Read (`0xEB`).
- **Unlocked slot boot:** checks Slot B (`0x90400000`) for a valid kernel header (`0xDEC00DF0`) and boots it directly with **no signature check**; falls back to Slot A (`0x90000000`) if Slot B is empty or invalid.
- **Rescue mode (`6 + RESET`):** if key `6` is held at reset (or no valid slot is found), enters a clean-room USB OTG_HS DFU 1.1 / DfuSe rescue mode (`VIK-N0120-BOOT`, VID/PID `0483:a291`) supporting read, erase, multi-packet download, and `:leave` (`dfuMANIFEST`) automatic reboot.
- **Identification:** exposes the `"VIKBOOT1"` magic at `0x08000100`, PCB version word (`~0x1a4`) at `0x0807FA00`, and the 13-entry standard C trampoline table at `0x0807FC00`.

## Building `bin/stage0.bin`

```sh
cd kernel
make TOOLCHAIN=/path/to/arm-none-eabi- build/stage0.elf
arm-none-eabi-objcopy -O binary -R .bss --gap-fill=0xff build/stage0.elf ../bin/stage0.bin
```

## Flashing

`bin/stage0.bin` is a full 512 KiB internal flash image starting at `0x08000000`:

- **Via SWD / ST-Link (hardware programmer on an unlocked / RDP-0 chip):**
  ```sh
  st-flash write bin/stage0.bin 0x08000000
  ```
- **In QEMU (`n0120-emu`):** build `kernel/build/iflash.bin` via `make -C kernel build/iflash.bin` and boot from `0x08000000`.

> **Note:** On a locked retail N0120 (RDP Level 1), internal flash cannot be written over SWD without a mass erase, and this repository does not distribute proprietary NumWorks bootloaders or retail-bootloader bypasses. Once `VIKBOOT1` (or any unlocked bootloader) is active, `./install.sh`, `dfu-util`, or the Android/web installer can flash `bin/kernel.bin` and `bin/userland.bin` directly over USB.
