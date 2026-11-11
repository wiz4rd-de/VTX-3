// Two-lane double vectors for the hot loops that run independent recursions side by side (fixed filters,
// footage summers). GCC/Clang vector extensions: every operation is the element-wise IEEE operation, so a
// lane computes exactly what the scalar code computes (no contraction: -ffp-contract=off applies). On SSE2,
// NEON and wasm simd128 the lanes share one register; elsewhere the compiler splits them. Compilers
// without the extension (MSVC) use the scalar loops, with bit-identical results.
#pragma once

#if (defined(__GNUC__) || defined(__clang__)) && !defined(VCX3_NO_VECTOR_EXT)
#define VCX3_VEC2 1

namespace vcx3::organ::simd {

typedef double f64x2 __attribute__((vector_size(16)));

inline f64x2 make(double a, double b) { return f64x2{a, b}; }
inline f64x2 splat(double a) { return f64x2{a, a}; }

}  // namespace vcx3::organ::simd

#else
#define VCX3_VEC2 0
#endif
