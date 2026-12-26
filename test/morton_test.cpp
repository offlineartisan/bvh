#include <bvh/v2/utils.h>

#include <climits>
#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {

void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "Morton test failed: " << msg << std::endl;
        std::exit(1);
    }
}

template <typename T>
T reference_split_bits(T x) {
    T result = 0;
    constexpr size_t bit_count = sizeof(T) * CHAR_BIT;
    for (size_t i = 0; 3 * i < bit_count; ++i)
        result |= ((x >> i) & T{1}) << (3 * i);
    return result;
}

template <typename T>
T reference_morton_encode(T x, T y, T z) {
    return reference_split_bits(x) | (reference_split_bits(y) << 1) | (reference_split_bits(z) << 2);
}

} // namespace

int main() {
    for (uint32_t i = 0; i < 65536u; ++i) {
        auto u16 = static_cast<uint16_t>(i);
        check(bvh::v2::split_bits(u16) == reference_split_bits(u16), "u16 split_bits");
        check(bvh::v2::split_bits(i) == reference_split_bits(i), "u32 split_bits");
    }

    for (uint32_t b = 0; b < 32; ++b) {
        uint32_t v = uint32_t{1} << b;
        check(bvh::v2::split_bits(v) == reference_split_bits(v), "u32 single bit");
    }
    for (uint32_t b = 0; b < 64; ++b) {
        uint64_t v = uint64_t{1} << b;
        check(bvh::v2::split_bits(v) == reference_split_bits(v), "u64 single bit");
    }

    const uint32_t edges32[] = { 0u, 1u, 0x3FFu, 0x400u, 0x7FFu, 0xFFFFu, 0xFFFFFFFFu };
    for (auto x : edges32)
        for (auto y : edges32)
            for (auto z : edges32)
                check(bvh::v2::morton_encode(x, y, z) == reference_morton_encode(x, y, z), "u32 edge");

    const uint64_t edges64[] = { 0ull, 1ull, 0x1FFFFFull, 0x200000ull, 0x3FFFFFull, 0xFFFFFFFFFFFFFFFFull };
    for (auto x : edges64)
        for (auto y : edges64)
            for (auto z : edges64)
                check(bvh::v2::morton_encode(x, y, z) == reference_morton_encode(x, y, z), "u64 edge");

    uint64_t state = 0x9e3779b97f4a7c15ull;
    auto next_u64 = [&] {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1Dull;
    };
    for (size_t i = 0; i < 4096; ++i) {
        auto x32 = static_cast<uint32_t>(next_u64());
        auto y32 = static_cast<uint32_t>(next_u64());
        auto z32 = static_cast<uint32_t>(next_u64());
        check(bvh::v2::morton_encode(x32, y32, z32) == reference_morton_encode(x32, y32, z32), "u32 rand");

        auto x64 = next_u64();
        auto y64 = next_u64();
        auto z64 = next_u64();
        check(bvh::v2::morton_encode(x64, y64, z64) == reference_morton_encode(x64, y64, z64), "u64 rand");
    }

    std::cout << "Morton encoding tests passed." << std::endl;
    return 0;
}
