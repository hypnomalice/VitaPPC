# VitaPPC

Clean-room MIT PowerPC (`Gekko` / `Broadway` / `Cell PPU`) → **PS Vita ARMv7 Cortex-A9 + NEON** static recompilation runtime and toolchain kit.

Zero extra Vita plugins required at runtime. Builds natively on both **VitaSDK** (`arm-vita-eabi-gcc`) and **host GCC/Clang** (full CTest unit suite).

## Modules

| Module | Header | Purpose |
|---|---|---|
| **Big-Endian Memory & Bulk NEON** | `vitappc/vitappc_mem.h` | Single-instruction ARMv7 `rev`/`rev16` loads/stores, 32-bit compact GC/Wii/PS3 arena (`MEM1` + `MEM2` + `LC` + optional SW-TLB), NEON `vrev16`/`vrev32`/`vrev64` bulk byte-swap, `sceDmacMemcpy` fast copy. |
| **Gekko / Broadway Paired Singles** | `vitappc/vitappc_ps.h` | Full 2×FP32 PowerPC Paired Singles (`float32x2_t` NEON) + GQR0..7 quantized `psq_l`/`psq_st` (F32/U8/U16/S8/S16 + signed 6-bit scale). |
| **AltiVec / VMX128 → NEON** | `vitappc/vitappc_vmx.h` | 128-bit vector math (`vmaddfp`, `vnmsubfp`, `vdot3`/`vdot4`, `vsel`, `vmrghw`/`vmrglw`, big-endian `vrev32q` load/store, and 2-instruction ARMv7 `vtbl4_u8` `vperm`) — ready for PS3 Cell PPU & Xbox 360 Xenon. |
| **NEON 3D Matrix & Skinning Batch** | `vitappc/vitappc_mtx.h` | NEON 3×4 / 4×4 matrix multiply, direct big-endian `PSMTXConcat`, 4-wide `vld3q`/`vst3q` vertex transform batches, and indexed matrix-palette skinning. |
| **O(1) Radix Indirect-Call Dispatch** | `vitappc/vitappc_dispatch.h` | Strict O(1) two-level 4 KiB page-table dispatcher (replaces `std::lower_bound` O(log N) searches), lazy L2 page allocation, REL/PRX range unload with zero leaks, O(1) HLE overrides, and 256-slot direct-mapped inline cache. |
| **Turnkey Vita GCC PGO + Hardening** | `vitappc/vitappc_pgo.h`, `cmake/VitaPPC_PGO.cmake`, `cmake/VitaPPC_Hardening.cmake` | Dual-stage GCC PGO (`__gcov_info_to_gcda` + `tools/vppc_merge_pgo.py`), automatic `vita-elf-create` 16 KiB SCE metadata gap (`VitaPPC_MetadataGap.ld`), Cortex-A9 hot/cold `-mthumb` I-cache presets, and build-time 48 MiB `PT_LOAD` ELF checker (`tools/vppc_check_elf.py`). |
| **3-Core Affinity & Timebase** | `vitappc/vitappc_sched.h` | Vita 444/222/222/166 MHz clock helper, Core 0/1/2 affinity pinning, overflow-safe GC/Wii/PS3 PowerPC timebase conversion, and zero-alloc frame-phase profiler. |

## Build & Test

### Host Unit Tests (CTest)
```bash
cmake -S . -B build-host -DVITAPPC_HOST_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-host -j
ctest --test-dir build-host --output-on-failure
```

### PS Vita (VitaSDK)
```bash
cmake -S . -B build-vita \
    -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release
cmake --build build-vita -j
```
