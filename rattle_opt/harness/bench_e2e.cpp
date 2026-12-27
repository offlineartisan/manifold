// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "manifold/manifold.h"

using namespace manifold;

static double ms_since(std::chrono::high_resolution_clock::time_point t0,
                       std::chrono::high_resolution_clock::time_point t1) {
  return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

template <typename Fn>
static double BenchMedianMs(int warmup, int rounds, Fn&& fn) {
  for (int i = 0; i < warmup; ++i) fn();
  std::vector<double> ts;
  ts.reserve(rounds);
  for (int i = 0; i < rounds; ++i) {
    auto t0 = std::chrono::high_resolution_clock::now();
    fn();
    auto t1 = std::chrono::high_resolution_clock::now();
    ts.push_back(ms_since(t0, t1));
  }
  std::sort(ts.begin(), ts.end());
  return ts[ts.size() / 2];
}

int main() {
  for (int segs : {128, 256, 512, 1024}) {
    Manifold sp = Manifold::Sphere(1.0, {segs});
    MeshGL gl = sp.GetMeshGL();
    const size_t nTri = gl.NumTri();
    const int rounds = segs <= 256 ? 25 : (segs <= 512 ? 15 : 8);

    double t_from = BenchMedianMs(3, rounds, [&]() {
      Manifold m(gl);
      volatile size_t nt = m.NumTri();
      (void)nt;
    });

    // Unmerged duplicate-vertex MeshGL triggers MergeMeshGLP Morton sort!
    MeshGL gl_open = gl;
    gl_open.mergeFromVert.clear();
    gl_open.mergeToVert.clear();
    // Create unshared vertices so every triangle edge is open for Merge()
    MeshGL soup;
    soup.numProp = 3;
    soup.vertProperties.resize(nTri * 9);
    soup.triVerts.resize(nTri * 3);
    for (size_t t = 0; t < nTri; ++t) {
      for (int j = 0; j < 3; ++j) {
        const uint32_t oldV = gl.triVerts[3 * t + j];
        const uint32_t newV = static_cast<uint32_t>(3 * t + j);
        soup.triVerts[newV] = newV;
        for (int c = 0; c < 3; ++c) {
          soup.vertProperties[3 * newV + c] =
              gl.vertProperties[gl.numProp * oldV + c];
        }
      }
    }
    const int mrounds = segs <= 256 ? 15 : (segs <= 512 ? 7 : 3);
    double t_merge = 0.0;
    if (segs <= 512) {
      t_merge = BenchMedianMs(1, mrounds, [&]() {
        MeshGL merged = soup.Merge();
        volatile size_t nm = merged.mergeFromVert.size();
        (void)nm;
      });
    }

    Manifold sp2 = sp.Translate(vec3(0.5));
    double t_bool = 0.0;
    if (segs <= 512) {
      t_bool = BenchMedianMs(2, segs <= 256 ? 20 : 10, [&]() {
        Manifold d = sp - sp2;
        volatile size_t nt = d.NumTri();
        (void)nt;
      });
    }

    std::printf("Sphere(%4d) nTri=%7zu: FromMeshGL=%.2fms  MergeSoup=%.2fms  BooleanSub=%.2fms\n",
                segs, nTri, t_from, t_merge, t_bool);
  }
  return 0;
}
