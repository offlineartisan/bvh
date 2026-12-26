## Summary

`bvh::v2::split_bits` in `src/bvh/v2/utils.h` currently runs a generic shift-and-mask loop for every unsigned integer width.
In addition, `MiniTreeBuilder::build_mini_trees` in `src/bvh/v2/mini_tree_builder.h` passes `size_t` coordinates to `morton_encode`, forcing 64-bit encoding even when `MortonCode` defaults to `uint32_t`.

This patch adds bit-exact specializations for 32-bit and 64-bit `split_bits` and `morton_encode`:

- When `__BMI2__` is enabled on x86/x86-64, uses `_pdep_u32` and `_pdep_u64` directly (shrinking code size by 59%).
- Without `__BMI2__`, uses unrolled constant-mask SWAR for 32-bit inputs (preserving GCC auto-vectorization and accelerating Clang loops) and `constexpr` 8-bit lookup tables (3 KiB total) for 64-bit inputs.
- Casts `x`, `y`, `z` to `MortonCode` before calling `morton_encode` in `MiniTreeBuilder::build_mini_trees`.
- Adds `test/morton_test.cpp` covering `uint16_t`, `uint32_t`, and `uint64_t` bit-exactness, including bit-10 (`uint32_t`) and bit-21 (`uint64_t`) edges.

## Benchmarks

Pinned to CPU 0 (`taskset -c 0`) on AMD Ryzen 9 7900X3D (Linux x86-64, GCC 16.2.1 and Clang 23.1.5).
Baseline is `master` (`ad9f7ee`).
Microbenchmarks time 262,144 calls (median of 25 rounds, microseconds).
`MiniTreeBuilder` builds a 262,144-primitive tree on 1 thread (median of 9 rounds, milliseconds).

### Default `-O3` (no `-march=native`)

| Workload | GCC `-O3` (base -> opt) | Clang `-O3` (base -> opt) |
|---|---|---|
| `loop_u32` (us) | 191.66 -> 193.66 (0.99x) | 645.56 -> 361.46 (1.79x) |
| `scalar_u32` (us) | 647.70 -> 645.90 (1.00x) | 636.85 -> 656.90 (0.97x) |
| `loop_u64` (us) | 766.38 -> 438.38 (1.75x) | 799.56 -> 450.16 (1.78x) |
| `scalar_u64` (us) | 848.17 -> 525.90 (1.61x) | 723.52 -> 558.82 (1.29x) |
| `MiniTreeBuilder` (ms) | 105.69 -> 106.00 (1.00x) | 119.55 -> 117.85 (1.01x) |

### `-O3 -march=native` (BMI2 + AVX-512 host)

| Workload | GCC `-march=native` | Clang `-march=native` |
|---|---|---|
| `scalar_u32` (us) | 647.57 -> 320.38 (2.02x) | 442.77 -> 306.52 (1.44x) |
| `scalar_u64` (us) | 798.69 -> 321.96 (2.48x) | 520.53 -> 344.68 (1.51x) |
| `loop_u32` (us) | 94.00 -> 174.55 (0.54x) | 83.12 -> 158.56 (0.52x) |
| `loop_u64` (us) | 199.22 -> 166.51 (1.20x) | 116.38 -> 163.81 (0.71x) |
| `MiniTreeBuilder` (ms) | 97.27 -> 97.40 (1.00x) | 109.25 -> 114.08 (0.96x) |

Tradeoff notes:
- On AVX-512 CPUs under `-march=native`, scalar `_pdep` speeds up per-element calls (`scalar_*`) by 1.44x to 2.48x, including non-vectorizable binning loops like `MiniTreeBuilder`.
- In pure tight loops without scatter, `_pdep` prevents AVX-512 auto-vectorization (`0.52x` to `0.71x` on AVX-512).
- End-to-end `MiniTreeBuilder` runtime is dominated by SAH mini-tree construction (~100 ms), so Morton binning is under 1% of total build time.

### Code Size and Stack Usage

With `g++ -std=c++20 -O3 -fstack-usage`, stack usage is unchanged (`8 B`) across default `-O3` and `-mbmi2`.
Object size changes from `530 B` to `3493 B` on default `-O3` (+3 KiB `constexpr` LUTs) and shrinks to `215 B` under `-mbmi2`.
No new external `nm -u` symbols are introduced.

## Verification

- `ctest` (6/6 tests including `morton_test` and `c_api_example`) passed under GCC 16.2.1 (`Release`), Clang 23.1.5 (`Release`), and GCC ASan+UBSan (`Debug`).
- `test/morton_test.cpp` compiled cleanly under `-Wall -Wextra -pedantic -Werror` without `-march=native` on GCC and Clang.
- Emulated ARM64 (`zig c++ -target aarch64-linux-musl -O3` + `qemu-aarch64-static`) passed 4,096 `u32` and 4,096 `u64` vectors with `0` bit difference.

## Disclosures

- **AI disclosure:** This patch, unit test, benchmark harness, and PR description were drafted with AI assistance and validated locally with CTest, sanitizers, cross-architecture parity checks, and pinned CPU-0 benchmarks.
- **Parity scope:** Bit-exact parity against the scalar reference was tested exhaustively over `uint16_t` and `0..65535` of `uint32_t`, all 32/64 single-bit inputs, edge-case matrices covering bit 10 (`uint32_t`) and bit 21 (`uint64_t`), and 4,096 randomized vectors per width across `-O3`, `-O3 -mbmi2`, ASan+UBSan, and emulated ARM64.
- **Proof scope:** Separate 30-bit (`u32`) and 63-bit (`u64`) 3D Morton kernels were proved bit-equivalent to reference bit-interleaving in Rattle on a local, unpublished `rattle-opt` branch (0 axioms). Those proofs cover the standalone Rattle kernels only and do not verify the C++20 implementation, `constexpr` table codegen, or `_pdep` intrinsic lowering in `src/bvh/v2/utils.h`.
