# VikFrimware

An **open-source kernel** and the **Vik Glass 26.4.2** firmware for the **NumWorks N0120** calculator.

- Its own open-source kernel (clock, screen, keypad, battery, sleep/wake, flash, USB): [`kernel/`](kernel)
- Clean-room open-source unlocked Stage-0 bootloader (`VIKBOOT1`, DFU 1.1 / DfuSe rescue mode): [`kernel/stage0.c`](kernel/stage0.c), [`bin/stage0.bin`](bin/stage0.bin) ([docs/BOOTLOADER.md](docs/BOOTLOADER.md))
- Full **Vik Glass 26.4.2** userland source (Minuit / Givre home screens, battery %, USB data link, runs games and Fiches): [`firmware/`](firmware)
- Slot A (the official firmware) stays on the calculator as a fallback

> ⚠️ **Read first.** `install.sh` flashes Slot B on an N0120 whose bootloader is **unlocked** (either an existing unlocked bootloader or our open-source [`VIKBOOT1`](docs/BOOTLOADER.md) bootloader). A stock locked bootloader will refuse unsigned Slot B kernels and keep booting Slot A. This repository contains only open-source code and ships no proprietary NumWorks bootloaders or dumps. Use at your own risk.

## Install (3 steps)

You need [Node.js](https://nodejs.org) 18 or newer and a USB cable.

**1. Get the files**
```sh
git clone https://github.com/VikouOff/VikFrimware.git
cd VikFrimware
```

**2. Put the calculator in rescue mode**
Plug it into the computer. Hold **6**, press the **RESET** button on the back (use a pen tip), release **6**.
The screen stays dark or shows the rescue screen: that's normal.

**3. Run the installer**
```sh
./install.sh            # Linux / macOS
```
On Windows: `npm install` then `npm run flash`.

It backs up the calculator's Slot B into `backups/`, writes the kernel and the firmware, and checks every
sector by reading it back. When it says **Done**, press **RESET**. That's it.

### If it says "No calculator found"
- **Linux:** give your user access to the USB device once:
  `sudo cp 99-numworks.rules /etc/udev/rules.d/ && sudo udevadm control --reload-rules`, then unplug/replug.
- **Windows:** install the WinUSB driver for "NumWorks Calculator" with [Zadig](https://zadig.akeo.ie).
- Check the cable carries data (some are charge-only), and that you are in rescue mode (step 2).

### Undo
Rescue mode again, then:
```sh
./install.sh --restore backups/slotB-XXXX.bin
```
Your games, saves and Slot A are never touched by the installer.

## What gets written

| Address | Size | Content | Installer |
|---|---|---|---|
| `0x90000000` | 4 MiB | Slot A (official firmware) | untouched |
| `0x90400000` | 64 KiB | **Vik kernel** (`bin/kernel.bin`) | written + verified |
| `0x90410000` | 64 KiB | External-apps trampoline | untouched |
| `0x90420000` | 1.375 MiB | **Vik Glass userland** (`bin/userland.bin`) | written + verified |
| `0x90580000` | … | Games, Fiches, saves, device name | untouched |

`bin/SHA256SUMS` lists the expected checksums; the installer refuses files that don't match.

## Build it yourself

You need the [xPack ARM GCC](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases) toolchain (plus Python 3 with `lz4` and `Pillow` for building the userland).

### Build the kernel & open-source bootloader (`VIKBOOT1`)
```sh
cd kernel
make GLASS=../firmware TOOLCHAIN=/path/to/arm-none-eabi-
cp build/kernel.bin ../bin/kernel.bin
arm-none-eabi-objcopy -O binary -R .bss --gap-fill=0xff build/stage0.elf ../bin/stage0.bin
```

### Build the Vik Glass 26.4.2 userland (`firmware/`)
```sh
cd firmware/epsilon
make PLATFORM=n0120 EMBED_EXTRA_DATA=1 EPSILON_VERSION=26.4.2 userland.B.allow3rdparty.elf
cd ../..
python3 tools/make_flash_image.py --version 26.4.2 \
  firmware/epsilon/output/release/n0120/userland.B.allow3rdparty.elf bin/userland.bin
cd bin && sha256sum kernel.bin userland.bin stage0.bin > SHA256SUMS
```

More details:
- Kernel architecture & hardware fixes: [docs/KERNEL.md](docs/KERNEL.md)
- Open-source unlocked bootloader (`VIKBOOT1`): [docs/BOOTLOADER.md](docs/BOOTLOADER.md)

## Licence

- `kernel/` (including `stage0.c`), `tools/`, scripts: MIT (see [LICENSE](LICENSE)).
- `firmware/` and `bin/userland.bin` are based on [NumWorks Epsilon](https://github.com/numworks/epsilon), licensed
  [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): non-commercial use only.
  NumWorks is a trademark of NumWorks SAS; this project is not affiliated with or endorsed by NumWorks.
