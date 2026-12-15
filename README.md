# VikFrimware

An **open-source kernel** and the **Vik Glass 26.4.2** firmware for the **NumWorks N0120** calculator.

- Its own kernel (clock, screen, keypad, battery, sleep/wake, flash, USB): all source in [`kernel/`](kernel)
- Vik Glass interface (Minuit / Givre home screens), runs games and Fiches
- Slot A (the official firmware) stays on the calculator as a fallback

> ⚠️ **Read first.** This only boots on an N0120 whose bootloader has been **unlocked** (it must accept an
> unsigned kernel in Slot B). A stock calculator will refuse it and keep booting the official firmware.
> This repo does not unlock the bootloader and ships no NumWorks binaries. Use at your own risk.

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

You need the [xPack ARM GCC](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases) toolchain
and an Epsilon source tree (the kernel reuses Epsilon's keyboard/event code for identical behaviour).

```sh
cd kernel
make GLASS=/path/to/epsilon TOOLCHAIN=/path/to/arm-none-eabi-
cp build/kernel.bin ../bin/kernel.bin
cd ../bin && sha256sum kernel.bin userland.bin > SHA256SUMS
```

The userland image is built from Epsilon (`make PLATFORM=n0120 EMBED_EXTRA_DATA=1 userland.B.allow3rdparty.elf`)
and packaged with `python3 tools/make_flash_image.py --version 26.4.2 <elf> bin/userland.bin`.

More details on how the kernel works: [docs/KERNEL.md](docs/KERNEL.md).

## Licence

- `kernel/`, `tools/`, scripts: MIT (see [LICENSE](LICENSE)).
- `bin/userland.bin` is built from [NumWorks Epsilon](https://github.com/numworks/epsilon), licensed
  [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): non-commercial use only.
  NumWorks is a trademark of NumWorks SAS; this project is not affiliated with or endorsed by NumWorks.
