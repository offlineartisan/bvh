#include <cstdint>
#include <cstdio>
#include <vector>

#include "bvh/v2/utils.h"
#include "bvh_rattle.h"

namespace {
template <typename T>
T ref_split_bits(T x) {
    constexpr size_t bit_count = sizeof(T) * CHAR_BIT;
    constexpr size_t log_bits = bvh::v2::round_up_log2(bit_count);
    auto mask = static_cast<T>(-1) >> (bit_count / 2);
    x &= mask;
    for (size_t i = log_bits - 1, n = size_t{1} << i; i > 0; --i, n >>= 1) {
        mask = (mask | (mask << n)) & ~(mask << (n / 2));
        x = (x | (x << n)) & mask;
    }
    return x;
}
template <typename T>
T ref_morton(T x, T y, T z) {
    return ref_split_bits(x) | (ref_split_bits(y) << 1) | (ref_split_bits(z) << 2);
}
}  // namespace

int main() {
    // 1. Exhaustive 10-bit & high-bit edge cases against full-domain reference
    for (uint32_t v = 0; v < 4096; ++v) {
        if (bvh::v2::split_bits<uint32_t>(v) != ref_split_bits<uint32_t>(v)) {
            std::fprintf(stderr, "split_bits<uint32_t> mismatch at %u\n", v);
            return 1;
        }
    }
    const uint64_t edges64[] = {0, 1, 0x7f, 0x80, 0x3fff, 0x1fffff, 0x200000, 0x3fffff, 0xffffffffULL, UINT64_MAX};
    for (uint64_t x : edges64)
        for (uint64_t y : edges64)
            for (uint64_t z : edges64)
                if (bvh::v2::morton_encode<uint64_t>(x, y, z) != ref_morton<uint64_t>(x, y, z)) {
                    std::fprintf(stderr, "morton_encode<uint64_t> edge mismatch\n");
                    return 2;
                }

    // 2. Direct FFI parity against proved Rattle base & opt kernels (4,099 points)
    constexpr size_t N = 4099;
    std::vector<uint32_t> x32(N), y32(N), z32(N), rb32(N), ro32(N);
    std::vector<uint64_t> x64(N), y64(N), z64(N), rb64(N), ro64(N);
    uint64_t rng = 0xabcdef123456789ULL;
    auto nxt = [&]() { rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27; return rng * 2685821657736338717ULL; };
    for (size_t i = 0; i < N; ++i) {
        x32[i] = static_cast<uint32_t>(nxt() & 0x3ffU);
        y32[i] = static_cast<uint32_t>(nxt() & 0x3ffU);
        z32[i] = static_cast<uint32_t>(nxt() & 0x3ffU);
        x64[i] = nxt() & 0x1fffffULL;
        y64[i] = nxt() & 0x1fffffULL;
        z64[i] = nxt() & 0x1fffffULL;
    }
    bvh_rattle_morton3d_32_encode_base(x32.data(), N, y32.data(), N, z32.data(), N, rb32.data(), N, N);
    bvh_rattle_morton3d_32_encode_opt (x32.data(), N, y32.data(), N, z32.data(), N, ro32.data(), N, N);
    bvh_rattle_morton3d_64_encode_base(x64.data(), N, y64.data(), N, z64.data(), N, rb64.data(), N, N);
    bvh_rattle_morton3d_64_encode_opt (x64.data(), N, y64.data(), N, z64.data(), N, ro64.data(), N, N);

    for (size_t i = 0; i < N; ++i) {
        uint32_t c32 = bvh::v2::morton_encode(x32[i], y32[i], z32[i]);
        uint64_t c64 = bvh::v2::morton_encode(x64[i], y64[i], z64[i]);
        if (c32 != rb32[i] || c32 != ro32[i] || c64 != rb64[i] || c64 != ro64[i]) {
            std::fprintf(stderr, "FFI mismatch at %zu\n", i);
            return 3;
        }
    }
    std::printf("PASS: bvh morton_encode parity (0 LSB diff vs Rattle & full-domain ref across %zu points + edges).\n", N);
    return 0;
}
