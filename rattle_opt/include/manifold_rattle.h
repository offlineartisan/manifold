// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Precondition: v_ptr, out_ptr non-NULL (for len > 0), non-aliasing,
// out_len == v_len.
void manifold_rattle_spread_bits3_base(const uint32_t* v_ptr, size_t v_len,
                                       uint32_t* out_ptr, size_t out_len);
void manifold_rattle_spread_bits3_opt(const uint32_t* v_ptr, size_t v_len,
                                      uint32_t* out_ptr, size_t out_len);

// Precondition: x_ptr, y_ptr, z_ptr, out_ptr non-NULL (for len > 0),
// out_ptr non-aliasing inputs, x_len == y_len == z_len == out_len.
void manifold_rattle_morton32_base(const uint32_t* x_ptr, size_t x_len,
                                   const uint32_t* y_ptr, size_t y_len,
                                   const uint32_t* z_ptr, size_t z_len,
                                   uint32_t* out_ptr, size_t out_len);
void manifold_rattle_morton32_opt(const uint32_t* x_ptr, size_t x_len,
                                  const uint32_t* y_ptr, size_t y_len,
                                  const uint32_t* z_ptr, size_t z_len,
                                  uint32_t* out_ptr, size_t out_len);

// Precondition: codes_ptr, digits_ptr non-NULL (for len > 0),
// non-aliasing, digits_len == codes_len, shift < 32.
void manifold_rattle_radix_digit_base(const uint32_t* codes_ptr,
                                      size_t codes_len, uint32_t shift,
                                      uint32_t mask, uint32_t* digits_ptr,
                                      size_t digits_len);
void manifold_rattle_radix_digit_opt(const uint32_t* codes_ptr,
                                     size_t codes_len, uint32_t shift,
                                     uint32_t mask, uint32_t* digits_ptr,
                                     size_t digits_len);

#ifdef __cplusplus
}
#endif
