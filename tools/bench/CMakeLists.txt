# vcx3_bench: the §9.1 render benchmark (AC-N1.1), linked with the release core. Built natively and with
# emcc (run under Node); tools/bench/run_bench.sh builds and runs both.
add_executable(vcx3_bench bench.cpp)
target_link_libraries(vcx3_bench PRIVATE vcx3_core)
target_compile_features(vcx3_bench PRIVATE cxx_std_17)
vcx3_apply_determinism(vcx3_bench)
vcx3_apply_warnings(vcx3_bench)

if(EMSCRIPTEN)
  set_target_properties(vcx3_bench PROPERTIES SUFFIX ".js")
  target_link_options(vcx3_bench PRIVATE -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1
    -sINITIAL_MEMORY=64MB)
endif()
