# Flow Ledger: `elalish/manifold`

## Step 1: Repo Audit, Target Sheet & Shipped Baseline
- **Repo:** `elalish/manifold`, base branch `master`, effective license `Apache-2.0` (root `LICENSE` and all target files: `src/collider.h`, `src/sort.cpp`, `src/boolean2.cpp`, `src/boolean2_offset.cpp`, `src/convolution.cpp`).
- **AI policy:** None found in `README.md`, `CONTRIBUTING.md`, `SECURITY.md`, `.github/`.
- **CLA / DCO:** None in `CONTRIBUTING.md`.
- **Formatter:** `.clang-format` (`BasedOnStyle: Google`, `PointerAlignment: Left`, `ReferenceAlignment: Left`, `DerivePointerAlignment: false`).
- **Open overlapping PRs:** `#1553 Dual bvh traversal` (does not overlap with Morton encoding/sorting).
- **Default Release build:** GCC 16.2.1, `-O3 -Wall -Wno-unknown-warning-option -Wno-unused -Wno-shorten-64-to-32 -Wno-sign-compare -Wno-alloc-size-larger-than -ffp-contract=off -fexcess-precision=standard`, `MANIFOLD_PAR=OFF`.
- **Baseline unit tests:** `./build_base/test/manifold_test --gtest_brief=1` -> **982/982 PASSED** (94.8s).
- **Baseline `perfTest` (pinned CPU 0):**
  - `nTri = 512`: `0.000784 s`
  - `nTri = 2048`: `0.010168 s`
  - `nTri = 8192`: `0.041492 s`
  - `nTri = 32768`: `0.194402 s`
  - `nTri = 131072`: `0.535869 s`
  - `nTri = 524288`: `2.57757 s`
- **Baseline `bench_e2e_base` (pinned CPU 0):**
  - `Sphere(128) nTri=8192`: `FromMeshGL=9.63ms`, `MergeSoup=39.02ms`, `BooleanSub=28.13ms`
  - `Sphere(256) nTri=32768`: `FromMeshGL=59.57ms`, `MergeSoup=142.32ms`, `BooleanSub=135.41ms`
  - `Sphere(512) nTri=131072`: `FromMeshGL=303.61ms`, `MergeSoup=664.01ms`, `BooleanSub=735.34ms`
  - `Sphere(1024) nTri=524288`: `FromMeshGL=1331.88ms`
- **Safety / rounding audits:**
  - Zero-extent axis (`bBox.max[a] == bBox.min[a]`): `la::max(vec3(0.0), NaN)` returns `0.0` (since `0.0 < NaN` is false), so `static_cast<uint32_t>(0.0)` is safe with no UB.
  - Reciprocal hoisting `inv = 1024.0 / (bBox.max - bBox.min)`: **REJECTED** due to rounding differences on exact cell boundaries (`807 / 9225` boundary points differ for `inv`, `1493 / 9225` for `p * inv + (-min * inv)`).

## Step 2: Portable Rattle Proofs (`rattle_opt/`)
- Reused `@rattle_dsp_proofs//dsp_core` (`expand_bits2_u32`, `expand_bits2_u32x8`, `morton32_scalar`, `load_u32x8`, `store_u32x8`, `Rattle.dsp_core.specs.Morton`, `Rattle.dsp_core.specs.Lemmas.SimdLanes`) and `@rattle_dsp_proofs//spatial_hpc/arborx:arborx_kernels`.
- `dup_scan.py --min 2 --extra rattle_opt`: **0 duplicates**.
- `//base:manifold_base_test`: **PASSED** (`#![total]`, `proved = True`, 0 axioms, 0 `unsafe`).
- `//opt:manifold_opt_test`: **PASSED** (`#![total]`, `proved = True`, 0 axioms, 0 `unsafe`).
- `//:manifold_bridge` & `//:libmanifold_rattle.so`: **BUILT** (`#![total]`, `proved = True`, 0 axioms, 0 `unsafe`).
- **Codegen check:** 343 `ymm` instructions (`vpslld` AVX2), `0` `ud2` traps in hot loops (only `_overflow` and `_panic` runtime stubs).
- **Planted-bug checks (Rattle):**
  - `opt/src/lib.rt`: changed `& vmask` -> `| vmask` -> rejected by Rattle build (exit 1).
  - `base/src/lib.rt`: changed `(code >> shift) & mask` -> `((code >> shift) & mask) ^ 1` -> rejected by theorem check on `manifold_radix_digit_scalar-returns` (exit 1).
- **FFI parity harness (`test_rattle_ffi`):** Exhaustive 10-bit `SpreadBits3` (`[0..1023]`) + `100,003` `Morton32` + 6 radix-digit passes -> **0 diffs**.
- **Microbenchmark (`bench_sort_morton`, pinned CPU 0, 30-bit Morton + 1% `kNoCode`):**
  - `n=1024`: `stable_sort=0.008ms`, `radix8=0.008ms (0.93x)`, `radix11=0.005ms (1.57x)`
  - `n=10000`: `stable_sort=0.391ms`, `radix8=0.049ms (8.03x)`, `radix11=0.038ms (10.33x)`
  - `n=65536`: `stable_sort=16.770ms`, `radix8=0.552ms (30.37x)`, `radix11=0.260ms (64.55x)`
  - `n=200000`: `stable_sort=36.696ms`, `radix8=6.060ms (6.06x)`, `radix11=3.437ms (10.68x)`
  - `n=500000`: `stable_sort=161.754ms`, `radix8=21.364ms (7.57x)`, `radix11=10.425ms (15.52x)`

## Step 3: Native Backport & Multi-Target Verification
- Pending.
