#include <cstdint>
#include <cstdio>
#include "collider.h"
using namespace manifold;
int main() {
  const Box boxes[] = {
    Box(vec3(-1.37, 0.13, -7.91), vec3(4.29, 3.81, 2.47)),
    Box(vec3(0.0, 0.0, 0.0), vec3(3.0, 7.0, 11.0)),
    Box(vec3(-100.3, 1e-6, 1e3), vec3(100.7, 1e-5, 1e3 + 3.0)),
  };
  size_t total = 0, diff_inv = 0, diff_fma = 0;
  for (const Box& box : boxes) {
    const vec3 size = box.max - box.min;
    const vec3 inv = 1024.0 / size;
    const vec3 negMinInv = -box.min * inv;
    for (int k = 0; k <= 1024; ++k) {
      for (int off : {-1, 0, 1}) {
        const double frac = (k + off * 1e-15) / 1024.0;
        const vec3 p = box.min + size * frac;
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
        total++;
        if (m_orig != m_inv) diff_inv++;
        if (m_orig != m_fma) diff_fma++;
      }
    }
  }
  std::printf("Boundary pts=%zu: diff_inv=%zu diff_fma=%zu\n", total, diff_inv, diff_fma);
  return 0;
}
