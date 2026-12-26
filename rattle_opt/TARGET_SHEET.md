# Target Sheet: bvh (`madmann91/bvh`)

## 1. Repository & Upstream Policy

- **Upstream URL:** `https://github.com/madmann91/bvh`
- **Base branch:** `master` (checked at `ad9f7ee3fa54014cef8e789a8d45a3c2e7a117d0`)
- **Root & file license:** MIT (`LICENSE.txt`, Copyright 2022 Arsène Pérard-Gayot; `copyleft_flag: false`)
- **AI policy:** None stated (`CONTRIBUTING.md` absent)
- **Issue-first policy:** None stated
- **Build & tests:** CMake C++20 (`-Wall -Wextra -pedantic -march=native` in `test/CMakeLists.txt`; header-only library `bvh` + optional C API `bvh_c`). CTest runs 5 tests: `simple_example`, `threadpool_test`, `serialize`, `benchmark`, `c_api_example`.
- **Work in flight (open PRs checked 2026-12-26):**
  - `#119` (`README.md` only). **Zero conflicts** with `src/bvh/v2/utils.h` or `src/bvh/v2/mini_tree_builder.h`.

## 2. Intended Execution Environments & Build Matrix

| Target / Preset | Hot-Path Backend | Compiler / Arch | Default FP Contraction | Stack Constraints | Verification Method |
|---|---|---|---|---|---|
| Default portable C++20 (`-O3`, no `-march=native`) | 7-bit 3D Morton LUT (`utils.h::morton_encode`) | `g++ -std=c++20 -O3` | N/A (exact integer path) | Standard | Native (pinned CPU-0) |
| Upstream test build (`-O3 -march=native`, BMI2) | Hardware BMI2 `_pdep_u32` / `_pdep_u64` | `g++ -std=c++20 -O3 -march=native` | N/A (exact integer path) | Standard | Native (pinned CPU-0) |
| ARM64 Linux (`aarch64-linux-musl`) | Portable 7-bit LUT fallback | `zig c++ -target aarch64-linux-musl -std=c++20 -O3` | N/A (exact integer path) | Standard | Emulated (`qemu-aarch64-static`, correctness only) |

## 3. Shipped-Build Impact Truth Table

- `src/bvh/v2/utils.h` (`split_bits`, `morton_encode`) is called per primitive during `MiniTreeBuilder::build_mini_trees` (`src/bvh/v2/mini_tree_builder.h:184`, invoked by `DefaultBuilder::build` whenever `bboxes.size() >= parallel_threshold`, default 1,024 primitives).
- Additionally, `mini_tree_builder.h:184` previously passed `size_t` coordinates (64-bit) to `morton_encode` even when `MortonCode` defaults to `uint32_t`. Casting coordinates to `MortonCode` avoids widening to 64-bit bit-splitting when `MortonCode` is 32-bit.

## 4. Numerical & Cross-Backend Contract

- **Regime A (Exact integer bit-interleaving, `0 LSB` drift):**
  - `morton_encode<T>(x, y, z) == split_bits<T>(x) | (split_bits<T>(y) << 1) | (split_bits<T>(z) << 2)` for every `x, y, z` across the entire `uint32_t` and `uint64_t` domains (including bit 10 of `uint32_t` -> bit 30/31 and bit 21 of `uint64_t` -> bit 63).
  - Reuses `@rattle_dsp_proofs//dsp_core` (`morton32_scalar`, `morton64_scalar`, `expand_bits2_u32x8`, `expand_bits2_u64x4`) on the 10-bit/21-bit 3D Morton domain (`0 LSB` parity).

## 5. Stack Frame Budget & Role of Rattle

- LUT tables are `static constexpr` in `.rodata` (1.5 KiB total, omitted under `__BMI2__`), 0 extra stack bytes.
- Rattle proves standalone x86-64 Linux scalar & AVX2 batch kernels (`bvh_base`, `bvh_opt`, 0 axioms); clean native C++20 patch ships in `src/bvh/v2/utils.h` and `src/bvh/v2/mini_tree_builder.h`.
