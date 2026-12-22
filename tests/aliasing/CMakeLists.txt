# VTX3Tests: aliasing checks of the finished plugin with AudioPluginsCore's meter (SPEC AC-E1.5). Added by
# plugin/CMakeLists.txt. The core's template_add_plugin_tests() links the plugin's shared code, as JUCE's format
# wrappers do, so the tests measure the code that ships. ctest prefix `VTX3Tests: `.
#
# The limit is the core's TEMPLATE_ALIASING_THRESHOLD_DB (CMake cache variable, default -90).
template_add_plugin_tests(VTX3 SOURCES test_aliasing.cpp)

# VTX3 publishes JUCE's recommended warnings, and the core turns warnings into errors for this target: treat the
# harness headers as system headers, so that only our own file is checked.
target_include_directories(VTX3Tests SYSTEM PRIVATE "${TEMPLATE_CORE_DIR}/harness/include")
