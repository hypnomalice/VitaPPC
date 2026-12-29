#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Merge one or more VitaPPC .gcov stream dumps from Vita into host .gcda files."""

import argparse
import os
import shutil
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


def main() -> int:
    ap = argparse.ArgumentParser(description="Merge VitaPPC .gcov streams into a CMake PGO profile directory")
    ap.add_argument("streams", nargs="+", type=Path, help="Input .gcov stream file(s) from Vita")
    ap.add_argument("--gcov-tool", default=None, help="Path to arm-vita-eabi-gcov-tool")
    args = ap.parse_args()

    tool = find_gcov_tool(args.gcov_tool)
    for stream in args.streams:
        if not stream.exists():
            print(f"[VitaPPC] ERROR: missing stream {stream}", file=sys.stderr)
            return 1
        print(f"[VitaPPC] Merging {stream} via {tool} ...")
        res = subprocess.run([tool, "merge-stream", str(stream)], check=False)
        if res.returncode != 0:
            print(f"[VitaPPC] ERROR: merge-stream failed on {stream} (rc={res.returncode})", file=sys.stderr)
            return res.returncode

    print("[VitaPPC] All PGO streams merged. Rebuild with -DVITAPPC_PGO=USE.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
