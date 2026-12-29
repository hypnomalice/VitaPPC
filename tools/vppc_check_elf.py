#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check an ELF32 binary's PT_LOAD segments against PS Vita's 48 MiB loader limit."""

import struct
import sys
from pathlib import Path

VITA_PT_LOAD_LIMIT = 48 * 1024 * 1024  # 50,331,648 bytes
WARN_HEADROOM = 2 * 1024 * 1024        # Warn under 2 MiB headroom


def check_elf(path: Path) -> int:
    data = path.read_bytes()
    if len(data) < 52 or data[:4] != b"\x7fELF":
        print(f"[VitaPPC] ERROR: {path} is not a valid ELF file", file=sys.stderr)
        return 2
    if data[4] != 1 or data[5] != 1:
        print(f"[VitaPPC] ERROR: {path} is not ELF32 little-endian", file=sys.stderr)
        return 2

    e_phoff, = struct.unpack_from("<I", data, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)

    max_seg = 0
    for idx in range(e_phnum):
        off = e_phoff + idx * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from(
            "<IIIIIIII", data, off
        )
        if p_type != 1:  # PT_LOAD
            continue
        seg_sz = max(p_filesz, p_memsz)
        if seg_sz > max_seg:
            max_seg = seg_sz
        headroom = VITA_PT_LOAD_LIMIT - seg_sz
        print(
            f"[VitaPPC] PT_LOAD[{idx}] vaddr=0x{p_vaddr:08x} filesz={p_filesz/1048576:.2f} MiB "
            f"memsz={p_memsz/1048576:.2f} MiB headroom={headroom/1024:.1f} KiB"
        )
        if seg_sz > VITA_PT_LOAD_LIMIT:
            print(
                f"[VitaPPC] FAIL: PT_LOAD[{idx}] exceeds Vita 48 MiB ceiling by {(seg_sz - VITA_PT_LOAD_LIMIT)/1024:.1f} KiB!",
                file=sys.stderr,
            )
            return 1
        if headroom < WARN_HEADROOM:
            print(
                f"[VitaPPC] WARN: PT_LOAD[{idx}] only has {headroom/1024:.1f} KiB below 48 MiB ceiling "
                f"(consider COLD_THUMB / PRX sharding).",
                file=sys.stderr,
            )

    print(
        f"[VitaPPC] ELF OK: largest PT_LOAD = {max_seg/1048576:.2f} MiB / 48.00 MiB "
        f"({(VITA_PT_LOAD_LIMIT - max_seg)/1048576:.2f} MiB free)"
    )
    return 0


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: vppc_check_elf.py <target.elf>", file=sys.stderr)
        return 2
    return check_elf(Path(sys.argv[1]))


if __name__ == "__main__":
    raise SystemExit(main())
