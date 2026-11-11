# Determinism lint (R-E14), run as a CTest: fails if any core source (core/**/*.h, *.cpp, except the
# deterministic math library itself: dmath.h, dmath.cpp, dmath_kernels.h) calls a platform transcendental
# or non-listed math function, or uses `long double`. Allowed platform math: sqrt, fabs, floor, ceil, trunc,
# fmod (use vcx3::dmath for the rest).
# Usage: cmake -DROOT=<repo> -P tests/check_determinism.cmake
if(NOT ROOT)
  message(FATAL_ERROR "ROOT not set")
endif()

set(forbidden "sin|cos|tan|asin|acos|atan|atan2|sinh|cosh|tanh|asinh|acosh|atanh|exp|exp2|expm1|log|log2|log10|log1p|logb|pow|cbrt|hypot|erf|erfc|tgamma|lgamma|round|lround|llround|rint|lrint|nearbyint|ldexp|frexp|scalbn|modf|remainder|remquo|fma")
set(call_re "(^|[^A-Za-z0-9_:.>])(std::)?(${forbidden})(f|l)?[ \t]*\\(")

file(GLOB_RECURSE files "${ROOT}/core/*.h" "${ROOT}/core/*.cpp")
set(errors "")
foreach(f ${files})
  get_filename_component(name "${f}" NAME)
  if(name STREQUAL "dmath.h" OR name STREQUAL "dmath.cpp" OR name STREQUAL "dmath_kernels.h")
    continue()
  endif()
  file(STRINGS "${f}" lines)
  set(n 0)
  foreach(line IN LISTS lines)
    math(EXPR n "${n} + 1")
    string(REGEX REPLACE "//.*$" "" code "${line}")
    if(code MATCHES "${call_re}")
      string(APPEND errors "${f}:${n}: platform math call (use vcx3::dmath): ${line}\n")
    endif()
    if(code MATCHES "long[ \t]+double")
      string(APPEND errors "${f}:${n}: long double is not allowed (R-E14): ${line}\n")
    endif()
  endforeach()
endforeach()

if(errors)
  message(FATAL_ERROR "Determinism lint failed:\n${errors}")
endif()
message(STATUS "Determinism lint passed (${ROOT}/core)")
