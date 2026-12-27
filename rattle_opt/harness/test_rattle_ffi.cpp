// SPDX-License-Identifier: Apache-2.0
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "collider.h"
#include "manifold_rattle.h"

int main() {
  using namespace manifold::collider_internal;
  constexpr size_t kN = 100003;  // includes SIMD tail (100003 % 8 == 3)
  std::mt19937 rng(0xC0DE1234u);
  std::vector<uint32_t> x(kN), y(kN), z(kN);
  std::vector<uint32_t> ref_sb(kN), base_sb(kN), opt_sb(kN);
  std::vector<uint32_t> ref_m(kN), base_m(kN), opt_m(kN);
  std::vector<uint32_t> ref_d(kN), base_d(kN), opt_d(kN);

  for (size_t i = 0; i < kN; ++i) {
    x[i] = rng() & 1023u;
    y[i] = rng() & 1023u;
    z[i] = rng() & 1023u;
  }
  // Edge cases at front
  x[0] = 0; y[0] = 0; z[0] = 0;
  x[1] = 1023; y[1] = 1023; z[1] = 1023;
  x[2] = 1023; y[2] = 0; z[2] = 0;
  x[3] = 0; y[3] = 1023; z[3] = 0;
  x[4] = 0; y[4] = 0; z[4] = 1023;

  // Exhaustive SpreadBits3 over all 10-bit inputs [0..1023]
  std::vector<uint32_t> all10(1024), all10_base(1024), all10_opt(1024);
  for (uint32_t i = 0; i < 1024; ++i) all10[i] = i;
  manifold_rattle_spread_bits3_base(all10.data(), 1024, all10_base.data(), 1024);
  manifold_rattle_spread_bits3_opt(all10.data(), 1024, all10_opt.data(), 1024);
  for (uint32_t i = 0; i < 1024; ++i) {
    const uint32_t ref = SpreadBits3(i);
    if (all10_base[i] != ref || all10_opt[i] != ref) {
      std::fprintf(stderr, "SpreadBits3 mismatch at %u: ref=%u base=%u opt=%u\n",
                   i, ref, all10_base[i], all10_opt[i]);
      return 1;
    }
  }

  for (size_t i = 0; i < kN; ++i) {
    ref_sb[i] = SpreadBits3(x[i]);
    ref_m[i] = SpreadBits3(x[i]) * 4u + SpreadBits3(y[i]) * 2u + SpreadBits3(z[i]);
  }

  manifold_rattle_spread_bits3_base(x.data(), kN, base_sb.data(), kN);
  manifold_rattle_spread_bits3_opt(x.data(), kN, opt_sb.data(), kN);
  manifold_rattle_morton32_base(x.data(), kN, y.data(), kN, z.data(), kN, base_m.data(), kN);
  manifold_rattle_morton32_opt(x.data(), kN, y.data(), kN, z.data(), kN, opt_m.data(), kN);

  for (size_t i = 0; i < kN; ++i) {
    if (base_sb[i] != ref_sb[i] || opt_sb[i] != ref_sb[i]) {
      std::fprintf(stderr, "sb3 batch mismatch at %zu\n", i);
      return 1;
    }
    if (base_m[i] != ref_m[i] || opt_m[i] != ref_m[i]) {
      std::fprintf(stderr, "morton32 batch mismatch at %zu: ref=%u base=%u opt=%u\n",
                   i, ref_m[i], base_m[i], opt_m[i]);
      return 1;
    }
  }

  for (uint32_t shift : {0u, 8u, 11u, 16u, 22u, 24u}) {
    const uint32_t mask = (shift == 22u) ? 0x3FFu : 0xFFu;
    manifold_rattle_radix_digit_base(ref_m.data(), kN, shift, mask, base_d.data(), kN);
    manifold_rattle_radix_digit_opt(ref_m.data(), kN, shift, mask, opt_d.data(), kN);
    for (size_t i = 0; i < kN; ++i) {
      const uint32_t ref = (ref_m[i] >> shift) & mask;
      if (base_d[i] != ref || opt_d[i] != ref) {
        std::fprintf(stderr, "radix_digit mismatch shift=%u i=%zu\n", shift, i);
        return 1;
      }
    }
  }

  std::printf("PASS: exhaustive 10-bit SpreadBits3 + %zu Morton32 + 6 radix-digit passes (0 diffs)\n", kN);
  return 0;
}
