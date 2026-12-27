// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <random>
#include <vector>

#if defined(__BMI2__)
#include <immintrin.h>
#endif

#include "collider.h"
#include "manifold_rattle.h"

using namespace manifold;

static double ms_since(std::chrono::high_resolution_clock::time_point t0,
                       std::chrono::high_resolution_clock::time_point t1) {
  return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

static void IndirectRadixSort8(std::vector<int>& order,
                               const std::vector<uint32_t>& keys,
                               std::vector<int>& tmp) {
  const size_t n = order.size();
  if (n < 64) {
    std::stable_sort(order.begin(), order.end(),
                     [&keys](int a, int b) { return keys[a] < keys[b]; });
    return;
  }
  uint32_t counts[4][256] = {};
  for (size_t i = 0; i < n; ++i) {
    const uint32_t k = keys[order[i]];
    counts[0][k & 0xFFu]++;
    counts[1][(k >> 8) & 0xFFu]++;
    counts[2][(k >> 16) & 0xFFu]++;
    counts[3][(k >> 24) & 0xFFu]++;
  }
  std::vector<int>* src = &order;
  std::vector<int>* dst = &tmp;
  for (int pass = 0; pass < 4; ++pass) {
    uint32_t* c = counts[pass];
    const int shift = pass * 8;
    // Skip pass if all keys share the same byte
    bool single = false;
    uint32_t sum = 0;
    uint32_t offsets[256];
    for (int b = 0; b < 256; ++b) {
      if (c[b] == n) {
        single = true;
        break;
      }
      offsets[b] = sum;
      sum += c[b];
    }
    if (single) continue;
    for (size_t i = 0; i < n; ++i) {
      const int idx = (*src)[i];
      const uint32_t bucket = (keys[idx] >> shift) & 0xFFu;
      (*dst)[offsets[bucket]++] = idx;
    }
    std::swap(src, dst);
  }
  if (src != &order) order.swap(tmp);
}

// 11-11-10 radix sort (3 passes max for full 32-bit uint32_t!)
static void IndirectRadixSort11(std::vector<int>& order,
                                const std::vector<uint32_t>& keys,
                                std::vector<int>& tmp) {
  const size_t n = order.size();
  if (n < 128) {
    std::stable_sort(order.begin(), order.end(),
                     [&keys](int a, int b) { return keys[a] < keys[b]; });
    return;
  }
  constexpr uint32_t kB0 = 2048;
  constexpr uint32_t kB1 = 2048;
  constexpr uint32_t kB2 = 1024;
  uint32_t c0[kB0] = {};
  uint32_t c1[kB1] = {};
  uint32_t c2[kB2] = {};
  for (size_t i = 0; i < n; ++i) {
    const uint32_t k = keys[i];
    c0[k & 0x7FFu]++;
    c1[(k >> 11) & 0x7FFu]++;
    c2[k >> 22]++;
  }
  auto do_pass = [&](uint32_t* c, uint32_t buckets, int shift, uint32_t mask,
                     std::vector<int>*& src, std::vector<int>*& dst) {
    uint32_t sum = 0;
    for (uint32_t b = 0; b < buckets; ++b) {
      if (c[b] == n) return;
      const uint32_t cnt = c[b];
      c[b] = sum;
      sum += cnt;
    }
    for (size_t i = 0; i < n; ++i) {
      const int idx = (*src)[i];
      (*dst)[c[(keys[idx] >> shift) & mask]++] = idx;
    }
    std::swap(src, dst);
  };
  std::vector<int>* src = &order;
  std::vector<int>* dst = &tmp;
  do_pass(c0, kB0, 0, 0x7FFu, src, dst);
  do_pass(c1, kB1, 11, 0x7FFu, src, dst);
  do_pass(c2, kB2, 22, 0x3FFu, src, dst);
  if (src != &order) order.swap(tmp);
}

int main() {
  std::mt19937_64 rng(42);
  std::uniform_real_distribution<double> dist(0.0, 1.0);

  // 1. Check parity of hoisted 1024.0 / size vs (pos - min) / size * 1024.0
  {
    const Box box(vec3(-1.37, 0.13, -7.91), vec3(4.29, 3.81, 2.47));
    const vec3 size = box.max - box.min;
    const vec3 inv = 1024.0 / size;
    const vec3 negMinInv = -box.min * inv;
    size_t diff_inv = 0, diff_fma = 0;
    const size_t kM = 2000000;
    for (size_t i = 0; i < kM; ++i) {
      const vec3 p(box.min.x + dist(rng) * size.x,
                   box.min.y + dist(rng) * size.y,
                   box.min.z + dist(rng) * size.z);
      const uint32_t m_orig = Collider::MortonCode(p, box);
      vec3 a = la::min(vec3(1023.0), la::max(vec3(0.0), (p - box.min) * inv));
      const uint32_t m_inv =
          collider_internal::SpreadBits3(static_cast<uint32_t>(a.x)) * 4 +
          collider_internal::SpreadBits3(static_cast<uint32_t>(a.y)) * 2 +
          collider_internal::SpreadBits3(static_cast<uint32_t>(a.z));
      vec3 b = la::min(vec3(1023.0), la::max(vec3(0.0), p * inv + negMinInv));
      const uint32_t m_fma =
          collider_internal::SpreadBits3(static_cast<uint32_t>(b.x)) * 4 +
          collider_internal::SpreadBits3(static_cast<uint32_t>(b.y)) * 2 +
          collider_internal::SpreadBits3(static_cast<uint32_t>(b.z));
      if (m_orig != m_inv) diff_inv++;
      if (m_orig != m_fma) diff_fma++;
    }
    std::printf("MortonCode parity over %zu random pts: diff_inv=%zu diff_fma=%zu\n",
                kM, diff_inv, diff_fma);

    // Check zero-extent axis safety
    const Box flat(vec3(1.0, 2.0, 3.0), vec3(1.0, 5.0, 3.0));
    const uint32_t m_flat = Collider::MortonCode(vec3(1.0, 3.5, 3.0), flat);
    std::printf("Flat-axis MortonCode = %u (expected 0x%x)\n", m_flat,
                collider_internal::SpreadBits3(512) * 2);
  }

  // 2. Benchmark Morton sort (random 30-bit Morton codes + 1% kNoCode)
  for (size_t n : {size_t(1024), size_t(10000), size_t(65536), size_t(200000), size_t(500000)}) {
    std::vector<uint32_t> keys(n);
    std::vector<uint32_t> xs(n), ys(n), zs(n);
    for (size_t i = 0; i < n; ++i) {
      xs[i] = rng() & 1023u;
      ys[i] = rng() & 1023u;
      zs[i] = rng() & 1023u;
      keys[i] = (i % 100 == 0) ? 0xFFFFFFFFu
                               : (collider_internal::SpreadBits3(xs[i]) * 4 +
                                  collider_internal::SpreadBits3(ys[i]) * 2 +
                                  collider_internal::SpreadBits3(zs[i]));
    }
    std::vector<int> o_ref(n), o_r8(n), o_r11(n), tmp(n);
    std::iota(o_ref.begin(), o_ref.end(), 0);
    o_r8 = o_ref;
    o_r11 = o_ref;
    std::stable_sort(o_ref.begin(), o_ref.end(),
                     [&keys](int a, int b) { return keys[a] < keys[b]; });
    IndirectRadixSort8(o_r8, keys, tmp);
    IndirectRadixSort11(o_r11, keys, tmp);
    assert(o_r8 == o_ref);
    assert(o_r11 == o_ref);

    const int rounds = n <= 10000 ? 100 : (n <= 100000 ? 30 : 15);
    auto bench = [&](auto fn) {
      std::vector<double> ts;
      ts.reserve(rounds);
      for (int r = 0; r < rounds; ++r) {
        std::vector<int> o(n);
        std::iota(o.begin(), o.end(), 0);
        auto t0 = std::chrono::high_resolution_clock::now();
        fn(o);
        auto t1 = std::chrono::high_resolution_clock::now();
        ts.push_back(ms_since(t0, t1));
      }
      std::sort(ts.begin(), ts.end());
      return ts[ts.size() / 2];
    };
    const double t_std = bench([&](std::vector<int>& o) {
      std::stable_sort(o.begin(), o.end(),
                       [&keys](int a, int b) { return keys[a] < keys[b]; });
    });
    const double t_r8 =
        bench([&](std::vector<int>& o) { IndirectRadixSort8(o, keys, tmp); });
    const double t_r11 =
        bench([&](std::vector<int>& o) { IndirectRadixSort11(o, keys, tmp); });
    std::printf("Sort n=%7zu: stable_sort=%.3fms  radix8=%.3fms (%.2fx)  radix11=%.3fms (%.2fx)\n",
                n, t_std, t_r8, t_std / t_r8, t_r11, t_std / t_r11);
  }
  return 0;
}
