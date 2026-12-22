# vtx3_bench: the §9.1 render benchmark (AC-N1.1), linked with the release core. Built natively and with
# emcc (run under Node); tools/bench/run_bench.sh builds and runs both.
add_executable(vtx3_bench bench.cpp)
target_link_libraries(vtx3_bench PRIVATE vtx3_core)
target_compile_features(vtx3_bench PRIVATE cxx_std_17)
vtx3_apply_determinism(vtx3_bench)
vtx3_apply_warnings(vtx3_bench)

if(EMSCRIPTEN)
  set_target_properties(vtx3_bench PROPERTIES SUFFIX ".js")
  target_link_options(vtx3_bench PRIVATE -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1
    -sINITIAL_MEMORY=64MB)
endif()
