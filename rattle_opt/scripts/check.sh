#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"
BUILD_DIR="$ROOT/rattle_opt/build"
mkdir -p "$BUILD_DIR"

(
  cd "$ROOT/rattle_opt"
  bazel test --disk_cache="$CACHE" --nocache_test_results \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    @rattle_dsp_proofs//dsp_core:dsp_core_test //base/... //opt/...
  bazel build --disk_cache="$CACHE" \
    --override_module=rattle="$RATTLE_DSP/rattle" \
    --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
    //:bvh_bridge //:libbvh_rattle.so
)
cp -f "$ROOT/rattle_opt/bazel-bin/libbvh_rattle.so" "$BUILD_DIR/"

g++ -std=c++20 -O3 -Wall -Wextra -I"$ROOT/src" -I"$ROOT/rattle_opt/include" \
  "$ROOT/rattle_opt/harness/test_rattle_ffi.cpp" \
  -L"$BUILD_DIR" -Wl,-rpath,"$BUILD_DIR" -lbvh_rattle -o "$BUILD_DIR/test_ffi"
"$BUILD_DIR/test_ffi"

g++ -std=c++20 -O3 -I"$ROOT/src" -I"$ROOT/rattle_opt/include" \
  "$ROOT/rattle_opt/harness/bench_rattle_ffi.cpp" \
  -L"$BUILD_DIR" -Wl,-rpath,"$BUILD_DIR" -lbvh_rattle -o "$BUILD_DIR/bench_ffi"
taskset -c 0 "$BUILD_DIR/bench_ffi"
