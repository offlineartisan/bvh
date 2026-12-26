# Morton encoding comparison

The Rattle proofs cover separate 30-bit and 63-bit encoders. Native tests cover the high bits beyond those domains. The table lookup implementation relies on comparisons with the original algorithm and a bit-by-bit reference.

Run from the root of this branch after installing the Rattle toolchain. To test the proposed C++ code, first copy its header into this checkout.

```sh
git show origin/perf/morton-byte-table:src/bvh/v2/utils.h > src/bvh/v2/utils.h
RATTLE_DSP=/path/to/rattle bash rattle_opt/scripts/check.sh
g++ -O3 -std=c++20 -Isrc rattle_opt/harness/bench_cpu.cpp -pthread -o bench_cpu
taskset -c 0 ./bench_cpu
```

For the baseline use the original header from ad9f7ee. The CPU benchmark takes medians over 25 rounds for encoding and nine for tree construction. The Rattle run used revision 2bf953f98f2ade10b7aca31f5a43814709d453fe.
