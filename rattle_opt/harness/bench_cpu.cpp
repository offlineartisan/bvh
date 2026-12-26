#include <ctime>
#include "bvh/v2/utils.h"
#include "bvh/v2/mini_tree_builder.h"
#include "bvh/v2/node.h"
#include "bvh/v2/bbox.h"
#include "bvh/v2/vec.h"
#include "bvh/v2/thread_pool.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

__attribute__((noinline)) uint32_t sc32(uint32_t x, uint32_t y, uint32_t z) { return bvh::v2::morton_encode(x, y, z); }
__attribute__((noinline)) uint64_t sc64(uint64_t x, uint64_t y, uint64_t z) { return bvh::v2::morton_encode(x, y, z); }

template <class Fn>
double bench_us(Fn&& fn, int rounds = 25) {
    volatile uint64_t sink = 0;
    std::vector<double> ts;
    for (int r = 0; r < rounds; ++r) {
        auto t0 = std::clock();
        sink ^= fn();
        auto t1 = std::clock();
        ts.push_back(1e6 * (t1 - t0) / CLOCKS_PER_SEC);
    }
    std::sort(ts.begin(), ts.end());
    return ts[rounds / 2];
}

int main() {
    constexpr size_t N = 262144;
    std::vector<uint32_t> x32(N), y32(N), z32(N);
    std::vector<uint64_t> x64(N), y64(N), z64(N);
    uint64_t st = 0x123456789abcdef0ull;
    auto rng = [&]() { st ^= st >> 12; st ^= st << 25; st ^= st >> 27; return st * 0x2545F4914F6CDD1Dull; };
    for (size_t i = 0; i < N; ++i) {
        x32[i] = static_cast<uint32_t>(rng()); y32[i] = static_cast<uint32_t>(rng()); z32[i] = static_cast<uint32_t>(rng());
        x64[i] = rng(); y64[i] = rng(); z64[i] = rng();
    }
    std::printf("loop_u32_us=%.2f\n", bench_us([&]() { uint64_t s=0; for (size_t i=0;i<N;++i) s ^= bvh::v2::morton_encode(x32[i], y32[i], z32[i]); return s; }));
    std::printf("scalar_u32_us=%.2f\n", bench_us([&]() { uint64_t s=0; for (size_t i=0;i<N;++i) s ^= sc32(x32[i], y32[i], z32[i]); return s; }));
    std::printf("loop_u64_us=%.2f\n", bench_us([&]() { uint64_t s=0; for (size_t i=0;i<N;++i) s ^= bvh::v2::morton_encode(x64[i], y64[i], z64[i]); return s; }));
    std::printf("scalar_u64_us=%.2f\n", bench_us([&]() { uint64_t s=0; for (size_t i=0;i<N;++i) s ^= sc64(x64[i], y64[i], z64[i]); return s; }));

    using Vec3 = bvh::v2::Vec<float, 3>;
    using BBox = bvh::v2::BBox<float, 3>;
    using Node = bvh::v2::Node<float, 3>;
    std::vector<BBox> bboxes(N);
    std::vector<Vec3> centers(N);
    for (size_t i = 0; i < N; ++i) {
        Vec3 c(static_cast<float>(rng() >> 40) * (100.0f / 16777216.0f),
               static_cast<float>(rng() >> 40) * (100.0f / 16777216.0f),
               static_cast<float>(rng() >> 40) * (100.0f / 16777216.0f));
        centers[i] = c;
        bboxes[i] = BBox(c - Vec3(0.01f), c + Vec3(0.01f));
    }
    bvh::v2::ThreadPool pool(1);
    bvh::v2::MiniTreeBuilder<Node>::Config cfg;
    double mt_us = bench_us([&]() {
        auto b = bvh::v2::MiniTreeBuilder<Node>::build(pool, bboxes, centers, cfg);
        return b.nodes.size();
    }, 9);
    std::printf("MiniTreeBuilder_ms=%.2f\n", mt_us / 1000.0);
    return 0;
}
