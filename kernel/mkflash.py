#!/usr/bin/env python3
"""Blank 8 MiB external flash with the Vik kernel and a userland in slot B.

    mkflash.py kernel.bin userland.bin flash.bin

No stock firmware in it: boot it in the simulator with
-global n0120-soc.boot-addr=0x90400400 (the kernel's vector table)."""
import sys

kernel, userland, out = sys.argv[1:4]
image = bytearray(b"\xff" * 0x800000)
k = open(kernel, "rb").read()
u = open(userland, "rb").read()
assert len(k) <= 0x10000, "kernel larger than its sector"
assert u[:4] == b"\xfe\xed\xc0\xde", "not a userland image (magic 0xDEC0EDFE)"
assert len(u) <= 0x3D0000, "userland runs into the persisting bytes"
image[0x400000:0x400000 + len(k)] = k
image[0x420000:0x420000 + len(u)] = u
open(out, "wb").write(image)
print(f"{out}: kernel {len(k)} B at 0x90400000, userland {len(u)} B at 0x90420000 "
      f"(expects {u[4:12].rstrip(bytes(1)).decode()})")
