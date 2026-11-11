# vcx3_plugin_tests: Catch2 + JUCE tests of the plugin and the standalone state-file logic (SPEC §13.4
# AC-PL2, AC-PL3, AC-S1.1 host path, AC-S3.1, AC-K2.2, and the standalone parts of AC-F1.1 / AC-F7.1).
# Added by plugin/CMakeLists.txt when VCX3_BUILD_PLUGIN and VCX3_BUILD_TESTS are both ON. The plugin sources
# are compiled into the test executable (no format wrapper), with the real AudioProcessor.
juce_add_console_app(vcx3_plugin_tests
  PRODUCT_NAME "vcx3_plugin_tests"
  NEEDS_WEB_BROWSER TRUE
  NEEDS_WEBVIEW2 TRUE)

file(GLOB VCX3_PLUGIN_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
target_sources(vcx3_plugin_tests PRIVATE ${VCX3_PLUGIN_TEST_SOURCES} ${VCX3_PLUGIN_SHARED_SOURCES})
# tests/ for the core tests' shared AC definitions (tests/panel/test_p_sync_hook.h).
target_include_directories(vcx3_plugin_tests PRIVATE "${VCX3_PLUGIN_INCLUDE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}"
                                                     "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(vcx3_plugin_tests PRIVATE ${VCX3_PLUGIN_DEFINITIONS})
target_compile_features(vcx3_plugin_tests PRIVATE cxx_std_17)
target_link_libraries(vcx3_plugin_tests
  PRIVATE
    vcx3_core
    vcx3_ui_data
    Catch2::Catch2
    ${VCX3_PLUGIN_JUCE_MODULES}
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

include(FetchContent)
FetchContent_GetProperties(Catch2)
list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)
catch_discover_tests(vcx3_plugin_tests DISCOVERY_MODE PRE_TEST TEST_PREFIX "plugin: ")
