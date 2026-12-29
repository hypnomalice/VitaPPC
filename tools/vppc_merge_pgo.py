#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Merge one or more VitaPPC .gcov stream dumps from Vita into host .gcda files."""

import argparse
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path


def find_gcov_tool(explicit: str | None) -> str:
    if explicit:
        return explicit
    vitasdk = os.environ.get("VITASDK")
    if vitasdk:
        for exe in ("arm-vita-eabi-gcov-tool", "arm-vita-eabi-gcov-tool.exe"):
            cand = Path(vitasdk) / "bin" / exe
            if cand.exists():
                return str(cand)
    for name in (
        "arm-vita-eabi-gcov-tool",
        "arm-vita-eabi-gcov-tool.exe",
        "gcov-tool",
        "gcov-tool.exe",
    ):
        found = shutil.which(name)
        if found:
            return found
    raise FileNotFoundError("Could not locate arm-vita-eabi-gcov-tool (set VITASDK or pass --gcov-tool)")


def extract_gcfn_paths(stream_bytes: bytes) -> list[str]:
    """Scan GCC __gcov_filename_to_gcfn records in a .gcov stream and return .gcda paths."""
    paths: list[str] = []
    seen: set[str] = set()
    n = len(stream_bytes)
    for magic, endian in ((b"nfcg", "<"), (b"gcfn", ">")):
        pos = 0
        while True:
            idx = stream_bytes.find(magic, pos)
            if idx < 0 or idx + 12 > n:
                break
            pos = idx + 4
            # GCC gcfn record layout: magic(4), version(4), str_words_or_len(4), path bytes...
            # Also handle compact format: magic(4), len(4), path bytes...
            for hdr_off in (8, 4):
                if idx + hdr_off + 4 > n:
                    continue
                val = struct.unpack_from(f"{endian}I", stream_bytes, idx + hdr_off)[0]
                for byte_len in (val, val * 4):
                    if byte_len < 5 or byte_len > 4096:
                        continue
                    start = idx + hdr_off + 4
                    end = start + byte_len
                    if end > n:
                        continue
                    raw = stream_bytes[start:end].split(b"\x00", 1)[0]
                    if not raw.endswith(b".gcda"):
                        continue
                    try:
                        decoded = raw.decode("utf-8")
                    except UnicodeDecodeError:
                        continue
                    if decoded not in seen:
                        seen.add(decoded)
                        paths.append(decoded)
                    break
    return paths


def ensure_parent_dirs(stream: Path, extra_dir: Path | None) -> int:
    created = 0
    if extra_dir is not None and not extra_dir.exists():
        extra_dir.mkdir(parents=True, exist_ok=True)
        created += 1
    data = stream.read_bytes()
    for gcda_path in extract_gcfn_paths(data):
        parent = Path(gcda_path).parent
        if str(parent) not in ("", ".") and not parent.exists():
            parent.mkdir(parents=True, exist_ok=True)
            created += 1
    return created


def main() -> int:
    ap = argparse.ArgumentParser(description="Merge VitaPPC .gcov streams into a CMake PGO profile directory")
    ap.add_argument("streams", nargs="+", type=Path, help="Input .gcov stream file(s) from Vita")
    ap.add_argument("--gcov-tool", default=None, help="Path to arm-vita-eabi-gcov-tool")
    ap.add_argument("--profile-dir", type=Path, default=None, help="Optional destination profile directory to pre-create")
    ap.add_argument("--allow-skip", action="store_true", help="Do not fail if gcov-tool reports ':Skip' entries")
    args = ap.parse_args()

    tool = find_gcov_tool(args.gcov_tool)
    total_skips = 0
    for stream in args.streams:
        if not stream.exists():
            print(f"[VitaPPC] ERROR: missing stream {stream}", file=sys.stderr)
            return 1
        created = ensure_parent_dirs(stream, args.profile_dir)
        if created:
            print(f"[VitaPPC] Created {created} missing PGO destination directory(ies) for {stream.name}")
        print(f"[VitaPPC] Merging {stream} via {tool} ...")
        res = subprocess.run(
            [tool, "merge-stream", str(stream)],
            capture_output=True,
            text=True,
            check=False,
        )
        if res.stdout:
            print(res.stdout, end="")
        if res.stderr:
            print(res.stderr, end="", file=sys.stderr)
        if res.returncode != 0:
            print(f"[VitaPPC] ERROR: merge-stream failed on {stream} (rc={res.returncode})", file=sys.stderr)
            return res.returncode

        combined = f"{res.stdout}\n{res.stderr}"
        skips = [ln.strip() for ln in combined.splitlines() if ":Skip" in ln]
        if skips:
            total_skips += len(skips)
            print(
                f"[VitaPPC] WARNING: gcov-tool reported {len(skips)} ':Skip' entries on {stream.name} "
                "(check that destination profile paths are writable and match build paths)",
                file=sys.stderr,
            )

    if total_skips > 0 and not args.allow_skip:
        print(
            f"[VitaPPC] ERROR: {total_skips} profile object(s) were skipped during merge. "
            "Pass --profile-dir or --allow-skip if intentional.",
            file=sys.stderr,
        )
        return 2

    print("[VitaPPC] All PGO streams merged. Rebuild with -DVITAPPC_PGO=USE.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
