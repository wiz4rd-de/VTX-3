# vtx3_core: the C++17 engine + panel library (no JUCE dependency, §9.4).
# Sources are globbed so that parallel work can add files without editing CMake.
file(GLOB VTX3_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/organ/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
file(GLOB VTX3_CORE_HEADERS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/include/vtx3/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/organ/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/panel/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h")

function(vtx3_define_core target test_build)
  add_library(${target} STATIC ${VTX3_CORE_SOURCES} ${VTX3_CORE_HEADERS})
  target_include_directories(${target}
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_compile_features(${target} PUBLIC cxx_std_17)
  target_compile_definitions(${target} PUBLIC VTX3_TEST_BUILD=${test_build})
  vtx3_apply_determinism(${target})
  vtx3_apply_warnings(${target})
  # The plugin links the core into shared modules (the VST3 is a .so on Linux), so its objects must be
  # position independent: Ubuntu's GCC defaults to PIE, which a shared object cannot use ("relocation
  # R_X86_64_PC32 ... recompile with -fPIC"). Both cores get it in every native build, so the tests and the
  # benchmark run the code the plugin ships. Emscripten links no shared modules.
  if(NOT EMSCRIPTEN)
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endif()
  # Data files the core embeds (the default bank is added here by S7 via banks/).
  if(EXISTS "${PROJECT_SOURCE_DIR}/banks/vtx3-default.vtx3bank")
    vtx3_embed_text(${target} vtx3_default_bank_text "${PROJECT_SOURCE_DIR}/banks/vtx3-default.vtx3bank")
    target_compile_definitions(${target} PRIVATE VTX3_HAVE_DEFAULT_BANK=1)
  endif()
endfunction()

# Release core: used by the plugin, the standalone and the web build.
vtx3_define_core(vtx3_core 0)

# Test core: the same sources with the test-only interface of §9.4 (core/include/vtx3/test_access.h).
if(VTX3_BUILD_TESTS)
  vtx3_define_core(vtx3_core_test 1)
endif()
