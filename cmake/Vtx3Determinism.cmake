# R-E14 determinism flags. Every target whose code affects rendered output (vtx3_core, vtx3_core_test,
# the web worklet module) calls vtx3_apply_determinism(). The same flags are used on every compiler so that
# native and WASM builds render bit-identically:
#   - no floating-point contraction (no FMA synthesis): -ffp-contract=off, MSVC /fp:precise
#   - no fast-math family optimisations
#   - never -mrelaxed-simd (Emscripten); -msimd128 is allowed because strict IEEE semantics are kept
#   - `long double` is banned in project code (checked by the determinism lint test)
#   - MSVC: Visual Studio 2022 (MSVC 19.30) or later. Earlier versions may contract a*b+c into an FMA under
#     /fp:precise when AVX2 code generation is enabled; since VS 2022 contractions need an explicit /fp:contract.
if(MSVC AND MSVC_VERSION LESS 1930)
  message(FATAL_ERROR "VTX-3 needs Visual Studio 2022 (MSVC 19.30) or later: older /fp:precise may emit FMA "
                      "contractions, which break bit-identical rendering (R-E14)")
endif()

function(vtx3_apply_determinism target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /fp:precise)
  else()
    target_compile_options(${target} PRIVATE
      -ffp-contract=off
      -fno-fast-math
      -fno-unsafe-math-optimizations
      -fno-associative-math
      -fno-reciprocal-math
      -fno-finite-math-only
      -fsigned-zeros)
    if(NOT EMSCRIPTEN AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86)$")
      # 32-bit x86 would use x87 excess precision; force SSE2 so doubles are doubles.
      target_compile_options(${target} PRIVATE -msse2 -mfpmath=sse)
    endif()
  endif()
endfunction()

# Warnings used for first-party code.
function(vtx3_apply_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wshadow -Wno-unused-parameter)
  endif()
endfunction()
