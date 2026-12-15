#!/usr/bin/env python3
"""Turn the userland built from the public Epsilon source into the image that goes into Slot B.

    make_flash_image.py <userland.B.allow3rdparty.elf> <output.bin> [--expect-address 0x9057ce8c]

The output is made of whole 64 KiB sectors, starting at the userland address (0x90420000 in Slot B) and
ending before the external apps (0x90580000): 'wirehax flash' writes only such images. Everything after
the signature area is 0xFF, as erased flash is, so that nothing is programmed there.

What is checked before writing anything:
  - the header: magic at both ends, software version the kernel expects, the addresses of the external
    apps, of the device name sector, and the RAM given to the userland;
  - that the image, its 1024-byte signature area included, ends before the first external app;
  - that only padding (0x00 or 0xFF) is replaced by 0xFF.
"""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

SECTOR = 0x10000
SIGNATURE_LENGTH = 0x400
def official_header(version: str) -> bytes:
    ver_bytes = version.encode("ascii")
    if len(ver_bytes) > 8:
        raise SystemExit(f"version too long: {version}")
    ver_bytes = ver_bytes.ljust(8, b"\0")
    # Slot B official Epsilon 26.x layout. Our userland announces the same RAM start for
    # the games, whatever its own variables take; the storage (address and size) may differ:
    # every tool reads it from the header.
    return (
        b"\xfe\xed\xc0\xde"
        + ver_bytes
        + bytes.fromhex("7c65002400a800000000589000007f90a41801240070032400007f9000047f90feedc0de")
    )
STORAGE_WORDS = slice(12, 20)  # offsets of the storage's address and size in the header
# The games are linked for the RAM start the running software announces (the page reads it). Those installed on
# the owner's calculator on 2026-12-14 were linked for 0x24011898 (a test build announced it): the userland's own
# variables must end before, or those games write over them and reset it when one is launched.
GAMES_RAM_START = 0x24011898


def nm_symbol(elf, name):
    out = subprocess.run(
        ["arm-none-eabi-nm", elf], capture_output=True, text=True, check=True
    ).stdout
    for line in out.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2] == name:
            return int(fields[0], 16)
    raise SystemExit(f"{name} not found in {elf}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("elf", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--expect-end", help="refuse if the image does not end at this address")
    parser.add_argument("--version", default="26.4.2", help="expected kernel/software version (default: 26.4.2)")
    args = parser.parse_args()

    start = 0x90420000  # where the kernel of Slot B starts the userland
    apps = 0x90580000  # first external app: the image must end before it

    with tempfile.TemporaryDirectory() as folder:
        binary = Path(folder) / "userland.bin"
        subprocess.run(
            ["arm-none-eabi-objcopy", "-O", "binary", str(args.elf), str(binary)],
            check=True,
        )
        raw = binary.read_bytes()
    end = nm_symbol(args.elf, "_userland_flash_end")
    signature_end = end + SIGNATURE_LENGTH
    useful = signature_end - start

    magic, version, ram_apps_end, footer = (
        struct.unpack_from("<I", raw, 0)[0],
        raw[4:12].rstrip(b"\0").decode(),
        struct.unpack_from("<I", raw, 32)[0],
        struct.unpack_from("<I", raw, 44)[0],
    )
    expected_hdr = official_header(args.version)
    fixed = bytearray(raw[:48])
    fixed[STORAGE_WORDS] = expected_hdr[STORAGE_WORDS]
    problems = []
    if bytes(fixed) != expected_hdr:
        problems.append(f"header differs from the official {args.version} one: {raw[:48].hex()}")
    if magic != 0xDEC0EDFE or footer != 0xDEC0EDFE:
        problems.append("header magic is missing")
    if signature_end > apps:
        problems.append(f"image ends at {signature_end:#x}, past the first external app")
    if any(byte not in (0x00, 0xFF) for byte in raw[useful:]):
        problems.append("something other than padding follows the image")
    ram_apps_start = nm_symbol(args.elf, "_external_apps_RAM_start")
    if ram_apps_start > GAMES_RAM_START:
        problems.append(f"the userland's own variables end at {ram_apps_start:#x}, after {GAMES_RAM_START:#x}: "
                        "the games installed would write over them")
    if args.expect_end and int(args.expect_end, 16) != end:
        problems.append(f"image ends at {end:#x}, not at {args.expect_end}")
    if problems:
        for problem in problems:
            print(f"REFUSED: {problem}", file=sys.stderr)
        raise SystemExit(1)

    image = raw[:useful] + b"\xFF" * (-useful % SECTOR)
    assert start + len(image) <= apps
    args.output.write_bytes(image)
    report = {
        "file": str(args.output),
        "address": hex(start),
        "length": hex(len(image)),
        "sectors": len(image) // SECTOR,
        "image_end": hex(signature_end),
        "spare_before_apps": hex(0x90580000 - (start + len(image))),
        "software_version": version,
        "external_apps_ram_end": hex(ram_apps_end),
        "sha256": hashlib.sha256(image).hexdigest(),
    }
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
