#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "bvh/v2/utils.h"
#include "bvh_rattle.h"

__attribute__((noinline))
uint64_t call_morton64(uint64_t x, uint64_t y, uint64_t z) {
    return bvh::v2::morton_encode(x, y, z);
}

__attribute__((noinline))
uint32_t call_morton32(uint32_t x, uint32_t y, uint32_t z) {
    return bvh::v2::morton_encode(x, y, z);
}

int main() {
    constexpr size_t N = 262144;
    constexpr int ROUNDS = 25;
    std::vector<uint64_t> x64(N), y64(N), z64(N), o64(N);
    std::vector<uint32_t> x32(N), y32(N), z32(N), o32(N);
    uint64_t rng = 0x123456789abcdef0ULL;
    auto nxt = [&]() { rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27; return rng * 2685821657736338717ULL; };
    for (size_t i = 0; i < N; ++i) {
        x64[i] = nxt() & 0x1fffffULL; x32[i] = static_cast<uint32_t>(x64[i] & 0x3ffU);
        y64[i] = nxt() & 0x1fffffULL; y32[i] = static_cast<uint32_t>(y64[i] & 0x3ffU);
        z64[i] = nxt() & 0x1fffffULL; z32[i] = static_cast<uint32_t>(z64[i] & 0x3ffU);
    }
    auto bench = [&](const char* name, auto fn) {
        for (int w = 0; w < 3; ++w) fn();
        std::vector<double> us;
        for (int r = 0; r < ROUNDS; ++r) {
            auto t0 = std::chrono::steady_clock::now(); fn(); auto t1 = std::chrono::steady_clock::now();
            us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        }
        std::sort(us.begin(), us.end());
        double m = us[us.size()/2];
        std::printf("%-26s median = %7.2f us (%5.2f ns/op)\n", name, m, m * 1000.0 / N);
    };
    volatile uint64_t sink = 0;
    bench("bvh_morton64_scalar", [&]() { for (size_t i = 0; i < N; ++i) o64[i] = call_morton64(x64[i], y64[i], z64[i]); sink ^= o64[N-1]; });
    bench("bvh_morton32_scalar", [&]() { for (size_t i = 0; i < N; ++i) o32[i] = call_morton32(x32[i], y32[i], z32[i]); sink ^= o32[N-1]; });
    bench("rattle_base_morton64", [&]() { bvh_rattle_morton3d_64_encode_base(x64.data(), N, y64.data(), N, z64.data(), N, o64.data(), N, N); sink ^= o64[N-1]; });
    bench("rattle_opt_morton64_avx2", [&]() { bvh_rattle_morton3d_64_encode_opt(x64.data(), N, y64.data(), N, z64.data(), N, o64.data(), N, N); sink ^= o64[N-1]; });
    bench("rattle_base_morton32", [&]() { bvh_rattle_morton3d_32_encode_base(x32.data(), N, y32.data(), N, z32.data(), N, o32.data(), N, N); sink ^= o32[N-1]; });
    bench("rattle_opt_morton32_avx2", [&]() { bvh_rattle_morton3d_32_encode_opt(x32.data(), N, y32.data(), N, z32.data(), N, o32.data(), N, N); sink ^= o32[N-1]; });
    return sink == 1234567 ? 1 : 0;
}
