# vtx3_web: the web build (§15.2). The release core plus web/worklet.cpp, compiled with the pinned emcc for
# Wasm Audio Worklets. Configured by web/build.sh (emcmake cmake -DVTX3_BUILD_WEB=ON); the outputs
# vtx3-core.js and vtx3-core.wasm land in VTX3_WEB_OUT (default: ui/public/).
set(VTX3_WEB_OUT "${PROJECT_SOURCE_DIR}/ui/public" CACHE PATH "Output directory of the web build")

# Shared memory (Wasm workers) needs atomics in every object file, so the core gets the same flags as the
# glue. -msimd128 keeps strict IEEE semantics (never -mrelaxed-simd, R-E14).
set(VTX3_WEB_COMPILE_FLAGS -msimd128 -sWASM_WORKERS)
target_compile_options(vtx3_core PRIVATE ${VTX3_WEB_COMPILE_FLAGS})

add_executable(vtx3_web worklet.cpp)
target_link_libraries(vtx3_web PRIVATE vtx3_core)
target_compile_options(vtx3_web PRIVATE ${VTX3_WEB_COMPILE_FLAGS})
vtx3_apply_determinism(vtx3_web)
vtx3_apply_warnings(vtx3_web)

set_target_properties(vtx3_web PROPERTIES
  OUTPUT_NAME "vtx3-core"
  SUFFIX ".js"
  RUNTIME_OUTPUT_DIRECTORY "${VTX3_WEB_OUT}")

target_link_options(vtx3_web PRIVATE
  -O3
  -msimd128
  -sAUDIO_WORKLET=1
  -sWASM_WORKERS=1
  -sENVIRONMENT=web
  -sMODULARIZE=1
  -sEXPORT_ES6=1
  -sEXPORT_NAME=createVtx3Core
  # Fixed shared memory: no growth while the audio thread holds views into it.
  -sINITIAL_MEMORY=64MB
  -sALLOW_MEMORY_GROWTH=0
  -sSTACK_SIZE=1MB
  -sEXIT_RUNTIME=0
  -sEXPORTED_FUNCTIONS=_malloc,_free
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString,stringToUTF8,lengthBytesUTF8,emscriptenRegisterAudioObject,emscriptenGetAudioObject)
