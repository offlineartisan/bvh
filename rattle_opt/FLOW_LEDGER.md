# Flow Ledger: `bvh` (`split_bits` & `morton_encode` 3D LUT/SWAR + BMI2)

- **Target repo:** `madmann91/bvh` (`master` @ `ad9f7ee`)
- **License:** MIT (`LICENSE.txt`)
- **Local branches:**
  - `rattle-opt`: standalone Rattle proof package (`rattle_opt/`)
  - `opt/morton-encode-lut-bmi2`: clean upstream C++20 patch (`2b80a96`, touches only `src/bvh/v2/utils.h`, `src/bvh/v2/mini_tree_builder.h`, `test/morton_test.cpp`, `test/CMakeLists.txt`)

## Proof & Soundness Gate
- `@rattle_dsp_proofs//dsp_core:dsp_core_test`, `//base:bvh_base_test`, `//opt:bvh_opt_test`: **PASSED**
- Axioms: **0** (`#![total]` on `base`, `opt`, and `bridge`)
- Duplicate definitions (`dup_scan.py --min 2`): **0** (reuses `dsp_core.specs.Morton` and `dsp_core.proofs.Morton`)
- Exported symbols `ud2` count (`bvh_rattle_morton3d_32_encode_{base,opt}`, `bvh_rattle_morton3d_64_encode_{base,opt}`): **0**
- Rattle planted-bug check: **REJECTED** by proof checker

## Verification Matrix (Native `opt/morton-encode-lut-bmi2` @ `2b80a96`)
- `ctest` (GCC 16.2.1 `Release` + `BVH_BUILD_C_API=ON`): **6/6 PASSED** (0.54 s, `-Wall -Wextra -pedantic`)
- `ctest` (Clang 23.1.5 `Release` + `BVH_BUILD_C_API=ON`): **6/6 PASSED** (0.53 s)
- `ctest` (GCC 16.2.1 Debug + ASan + UBSan + `BVH_BUILD_C_API=ON`): **6/6 PASSED** (19.46 s)
- Standalone default `-O3 -Wall -Wextra -pedantic -Werror` (no `-march=native`): **PASSED** on GCC 16.2.1 and Clang 23.1.5
- Direct C++ FFI parity (`-O3`, `-O3 -mbmi2`, `-O2 -fsanitize=address,undefined`): **PASSED** (`0` bit difference across 65,536 `u16`/`u32` inputs, all 32/64 single-bit masks, bit-10/bit-21 edge matrices, and 4,096 Rattle FFI vectors for both `u32` and `u64`)
- Native planted-bug checks (BMI2 mask bug, `u64` LUT bug, `u32` SWAR mask bug): **ALL 3 CAUGHT**
- Emulated ARM64 parity (`zig c++ -target aarch64-linux-musl -O3` + `qemu-aarch64-static`): **PASSED** (4,096 `u32` + 4,096 `u64`, `0` bit difference)
- Cost audit (`g++ -std=c++20 -O3 -fstack-usage`):
  - Stack frame: `8 B -> 8 B` for both `m32` and `m64` (across default `-O3` and `-O3 -mbmi2`)
  - Object `.text` + `.rodata`: `530 B -> 3493 B` on default `-O3` (+2963 B for 3 KiB `constexpr` 8-bit tables); `530 B -> 215 B` (-59%) under `-mbmi2`; `0 B` `.data`/`.bss`; `0` new external `nm -u` symbols

## Pinned CPU-0 Measurements (AMD Ryzen 9 7900X3D, `taskset -c 0`, N=262,144, 25 rounds median)
- Default `g++ -std=c++20 -O3`:
  - `loop_u32`: `191.66 -> 193.66 us` (`0.99x`), `scalar_u32`: `647.70 -> 645.90 us` (`1.00x`)
  - `loop_u64`: `766.38 -> 438.38 us` (**1.75x**), `scalar_u64`: `848.17 -> 525.90 us` (**1.61x**)
  - `MiniTreeBuilder::build` (1T, 9 rounds): `105.69 -> 106.00 ms` (`1.00x`)
- Default `clang++ -std=c++20 -O3`:
  - `loop_u32`: `645.56 -> 361.46 us` (**1.79x**), `scalar_u32`: `636.85 -> 656.90 us` (`0.97x`)
  - `loop_u64`: `799.56 -> 450.16 us` (**1.78x**), `scalar_u64`: `723.52 -> 558.82 us` (**1.29x**)
  - `MiniTreeBuilder::build` (1T, 9 rounds): `119.55 -> 117.85 ms` (`1.01x`)
- `g++ -std=c++20 -O3 -march=native` (BMI2 + AVX-512):
  - `scalar_u32`: `647.57 -> 320.38 us` (**2.02x**), `scalar_u64`: `798.69 -> 321.96 us` (**2.48x**)
  - `loop_u64`: `199.22 -> 166.51 us` (**1.20x**), `loop_u32`: `94.00 -> 174.55 us` (`0.54x`, scalar `_pdep` disables AVX-512 auto-vectorization)
  - `MiniTreeBuilder::build` (1T): `97.27 -> 97.40 ms` (`1.00x`)
- `clang++ -std=c++20 -O3 -march=native` (BMI2 + AVX-512):
  - `scalar_u32`: `442.77 -> 306.52 us` (**1.44x**), `scalar_u64`: `520.53 -> 344.68 us` (**1.51x**)
  - `loop_u32`: `83.12 -> 158.56 us` (`0.52x`), `loop_u64`: `116.38 -> 163.81 us` (`0.71x`)
  - `MiniTreeBuilder::build` (1T): `109.25 -> 114.08 ms` (`0.96x`)
