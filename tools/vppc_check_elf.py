#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check an ELF32 binary's PT_LOAD segments against PS Vita's 48 MiB loader limit."""

import struct
import sys
from pathlib import Path

VITA_PT_LOAD_LIMIT = 48 * 1024 * 1024  # 50,331,648 bytes
WARN_HEADROOM = 2 * 1024 * 1024        # Warn under 2 MiB headroom


def check_elf(path: Path) -> int:
    try:
        file_size = path.stat().st_size
    except OSError as exc:
        print(f"[VitaPPC] ERROR: cannot stat {path}: {exc}", file=sys.stderr)
        return 2

    if file_size < 52:
        print(f"[VitaPPC] ERROR: {path} is not a valid ELF file", file=sys.stderr)
        return 2

    with path.open("rb") as f:
        ehdr = f.read(52)
        if len(ehdr) < 52 or ehdr[:4] != b"\x7fELF":
            print(f"[VitaPPC] ERROR: {path} is not a valid ELF file", file=sys.stderr)
            return 2
        if ehdr[4] != 1 or ehdr[5] != 1:
            print(f"[VitaPPC] ERROR: {path} is not ELF32 little-endian", file=sys.stderr)
            return 2

        e_phoff, = struct.unpack_from("<I", ehdr, 28)
        e_phentsize, e_phnum = struct.unpack_from("<HH", ehdr, 42)

        phdr_bytes = e_phnum * e_phentsize
        if e_phnum > 0:
            if e_phentsize < 32:
                print(
                    f"[VitaPPC] ERROR: invalid e_phentsize={e_phentsize} in {path}",
                    file=sys.stderr,
                )
                return 2
            if e_phoff > file_size or phdr_bytes > file_size - e_phoff:
                print(
                    f"[VitaPPC] ERROR: PHDR table out of bounds (off={e_phoff}, size={phdr_bytes}, file={file_size})",
                    file=sys.stderr,
                )
                return 2
            f.seek(e_phoff)
            phdrs = f.read(phdr_bytes)
            if len(phdrs) != phdr_bytes:
                print(f"[VitaPPC] ERROR: truncated PHDR table in {path}", file=sys.stderr)
                return 2
        else:
            phdrs = b""

    max_seg = 0
    for idx in range(e_phnum):
        off = idx * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from(
            "<IIIIIIII", phdrs, off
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
