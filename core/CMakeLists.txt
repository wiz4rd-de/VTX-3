# vcx3_core: the C++17 engine + panel library (no JUCE dependency, §9.4).
# Sources are globbed so that parallel work can add files without editing CMake.
file(GLOB VCX3_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/organ/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB VCX3_CORE_HEADERS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/vcx3/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/organ/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")

function(vcx3_define_core target test_build)
  add_library(${target} STATIC ${VCX3_CORE_SOURCES} ${VCX3_CORE_HEADERS})
  target_include_directories(${target}
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_features(${target} PUBLIC cxx_std_17)
  target_compile_definitions(${target} PUBLIC VCX3_TEST_BUILD=${test_build})
  vcx3_apply_determinism(${target})
  vcx3_apply_warnings(${target})
  # Data files the core embeds (the default bank is added here by S7 via banks/).
  if(EXISTS "${PROJECT_SOURCE_DIR}/banks/vcx3-default.vcx3bank")
    vcx3_embed_text(${target} vcx3_default_bank_text "${PROJECT_SOURCE_DIR}/banks/vcx3-default.vcx3bank")
    target_compile_definitions(${target} PRIVATE VCX3_HAVE_DEFAULT_BANK=1)
  endif()
endfunction()

# Release core: used by the plugin, the standalone and the web build.
vcx3_define_core(vcx3_core 0)
# The plugin links the release core into shared modules (the VST3 is a .so on Linux), so its objects must be
# position independent: Ubuntu's GCC defaults to PIE, which a shared object cannot use ("relocation
# R_X86_64_PC32 ... recompile with -fPIC"). Set for every native build, so the plugin and the benchmark use the
# same code; macOS and Windows code is unaffected in practice. Emscripten links no shared modules.
if(NOT EMSCRIPTEN)
  set_target_properties(vcx3_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

# Test core: the same sources with the test-only interface of §9.4 (core/include/vcx3/test_access.h).
if(VCX3_BUILD_TESTS)
  vcx3_define_core(vcx3_core_test 1)
endif()
