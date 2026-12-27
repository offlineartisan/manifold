# Target Sheet: `elalish/manifold`

## Integration & Policy Rules
- **Repository:** `elalish/manifold` (`upstream/master`)
- **Base branch:** `master` (verified via `git branch -a` and `CONTRIBUTING.md`)
- **License (root):** `Apache-2.0` (`LICENSE`)
- **License (target files):** `Apache-2.0` in `src/collider.h`, `src/sort.cpp`, `src/boolean2.cpp`, `src/boolean2_offset.cpp`, `src/convolution.cpp`
- **Copyleft status:** Permissive (`Apache-2.0`). `rattle-opt` may be pushed to fork after sanitization.
- **AI policy:** None found in `README.md`, `CONTRIBUTING.md`, `SECURITY.md`, or `.github/` (disclose AI authorship in PR body per `rattlecage-pr`).
- **CLA / DCO:** None in `CONTRIBUTING.md` (requests standard GitHub PR review and Google's Open Source Community Guidelines).
- **Formatter:** `.clang-format` (`BasedOnStyle: Google`, `PointerAlignment: Left`, `ReferenceAlignment: Left`, `DerivePointerAlignment: false`).
- **Compiler flags (default Linux Release):** GCC 16.2.1, `-O3 -Wall -Wno-unknown-warning-option -Wno-unused -Wno-shorten-64-to-32 -Wno-sign-compare -Wno-alloc-size-larger-than -ffp-contract=off -fexcess-precision=standard`. No `-march=native` or `-mbmi2`.
- **Open PRs touching `collider`/`sort`:** `#1553 Dual bvh traversal` (disjoint from Morton coding & Morton sorting).

## Execution Targets & Backends
- Default build: `MANIFOLD_PAR=OFF`, `BUILD_SHARED_LIBS=ON`, `CMAKE_BUILD_TYPE=Release`, `MANIFOLD_CBIND=ON` (disabled for fast iteration here), `MANIFOLD_TEST=ON`.
- Parallel backend: `MANIFOLD_PAR=ON` (TBB; `src/parallel.h` uses `LSB_radix_sort` only for contiguous integral arrays without comparator, NOT for indirect `stable_sort` on indices).
- Portable C++17 (no x86-only assumptions without `#if defined(__BMI2__)` guard and scalar fallback).

## Candidate Targets & Numerical Contract
1. **Primary (`src/sort.cpp:199,332,489`, `src/boolean2.cpp:821`, `src/boolean2_offset.cpp:571`, `src/convolution.cpp:1335`):**
   - Indirect `stable_sort` over 30-bit Morton codes (`uint32_t`, plus `kNoCode = 0xFFFFFFFFu` sentinel in `src/sort.cpp`).
   - **Contract (Regime A):** Exact stable ordering by 32-bit unsigned Morton key (identical output permutation to `std::stable_sort`).
   - **Optimization:** Replace $O(n \log n)$ indirect `stable_sort` with linear-time stable LSD radix sort (11-11-10 or 8-8-8-8 bit passes; skip passes where all keys share a byte/digit, fallback to insertion/std::stable_sort for small `n`).
2. **Primary (`src/collider.h:317-323,489-497`):**
   - `collider_internal::SpreadBits3(uint32_t)` (10-bit to 30-bit Morton bit-expansion) and `Collider::MortonCode(vec3, Box)`.
   - **Contract (Regime A):** Exact 30-bit Morton code matching `SpreadBits3(x) * 4 + SpreadBits3(y) * 2 + SpreadBits3(z)`.
   - **Note on NaN edge case:** `la::max(vec3(0.0), NaN)` evaluates `0.0 < NaN ? NaN : 0.0` which yields `0.0`; `la::min(vec3(1023.0), 0.0)` yields `0.0`. Zero-extent axis (`bBox.max[a] == bBox.min[a]`) therefore already clamps cleanly to `0` without UB on `static_cast<uint32_t>`.
   - **Note on FP64 reciprocal hoisting:** Must check whether `1024.0 * ((pos - min) * (1.0 / size))` vs `1024.0 * ((pos - min) / size)` preserves exact integer Morton codes on boundary values and real meshes.
   - **Note on BMI2 `_pdep_u32`:** Only active when compiled with `__BMI2__` (not enabled in default shipped build). Guard properly if added; never claim default-build speedup from `__BMI2__`.
   - **Rattle proof reuse:** Directly reuse `@rattle_dsp_proofs//dsp_core` (`expand_bits2_u32`, `expand_bits2_u32x8`, `morton32_scalar`, `Rattle.dsp_core.specs.Morton`) and `@rattle_dsp_proofs//spatial_hpc/arborx:arborx_kernels`.

## Verification Coverage
- **Host:** AMD Ryzen 9 7900X3D (x86-64 Linux), AVX2/AVX-512/BMI2, GCC 16.2.1.
- **Native checks:** `manifold_test`, ASan+UBSan build, planted-bug checks, `clang-format --dry-run --Werror`, `-fstack-usage` check, pinned CPU-0 (`taskset -c 0`) multi-arm benchmarks on real `Manifold` workloads.
- **Rattle proofs:** x86-64 Linux `rattle_opt/` (`//base`, `//opt`, `//:manifold_bridge`, `//:libmanifold_rattle.so`), `#![total]`, `proved = True`, 0 axioms, 0 `unsafe`, 0 `dsp_core` duplicates.
