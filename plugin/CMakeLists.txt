# VTX-3 plugin (VST3, AU on macOS) and standalone app (SPEC §9.2, §9.3, §9.4). Added by the root CMakeLists.txt
# when VTX3_BUILD_PLUGIN is ON, after AudioPluginsCore has provided JUCE (unmodified).
#
# VTX-3 calls juce_add_plugin itself instead of the core's add_template_plugin(), which has no web-view editor,
# no custom standalone app and other bundle IDs and formats than SPEC §9.3.
#
# macOS universal binaries: configure with -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" (CI); a local build may
# use the host architecture only.

# ---------------------------------------------------------------------------------------------------------
# Windows: the WebView2 SDK (static loader, NEEDS_WEBVIEW2) is fetched by the build from nuget.org, pinned by
# version and SHA-256, and handed to JUCE's FindWebView2 through JUCE_WEBVIEW2_PACKAGE_LOCATION.
set(VTX3_WEBVIEW2_VERSION "1.0.3485.44")
set(VTX3_WEBVIEW2_SHA256 "bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e")
if(WIN32)
  set(vtx3_wv2_root "${CMAKE_BINARY_DIR}/_deps/webview2")
  set(vtx3_wv2_dir "${vtx3_wv2_root}/Microsoft.Web.WebView2.${VTX3_WEBVIEW2_VERSION}")
  if(NOT EXISTS "${vtx3_wv2_dir}/build/native/include/WebView2.h")
    set(vtx3_wv2_pkg "${vtx3_wv2_root}/Microsoft.Web.WebView2.${VTX3_WEBVIEW2_VERSION}.nupkg")
    file(DOWNLOAD
      "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${VTX3_WEBVIEW2_VERSION}"
      "${vtx3_wv2_pkg}"
      EXPECTED_HASH SHA256=${VTX3_WEBVIEW2_SHA256}
      TLS_VERIFY ON
      STATUS vtx3_wv2_status)
    list(GET vtx3_wv2_status 0 vtx3_wv2_code)
    if(NOT vtx3_wv2_code EQUAL 0)
      message(FATAL_ERROR "Could not download the WebView2 SDK ${VTX3_WEBVIEW2_VERSION}: ${vtx3_wv2_status}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${vtx3_wv2_pkg}" DESTINATION "${vtx3_wv2_dir}")
  endif()
  set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${vtx3_wv2_root}")
endif()

# ---------------------------------------------------------------------------------------------------------
# The UI bundle. By default the build runs `npm ci` (when package-lock.json changes) and `npm run build` at
# the repository root (Vite root ui/, output ui/dist), then packs ui/dist into one zip that is embedded with
# juce_add_binary_data. VTX3_UI_DIST_DIR points the build at an already built bundle instead (no npm).
set(VTX3_UI_DIST_DIR "" CACHE PATH "Prebuilt UI bundle (a ui/dist directory); empty = build ui/ with npm")
set(VTX3_UI_ZIP "${CMAKE_CURRENT_BINARY_DIR}/ui/ui_bundle.zip")
set(VTX3_PACK_UI "${CMAKE_CURRENT_SOURCE_DIR}/cmake/pack_ui.cmake")
# Web-only files are not embedded: web/build.sh writes the WASM core with its Audio Worklet glue
# (vtx3-core.js, vtx3-core.wasm, a .wasm.map) and the page module (vtx3-web*.js) into ui/public/, and Vite copies
# ui/public/ into the root of ui/dist. The desktop editor runs the core natively and never loads them. A
# regular expression over the paths inside ui/dist (no backslashes or semicolons: it passes through the shell).
set(VTX3_UI_WEB_ONLY "^(vtx3-core[.][^/]*|vtx3-web[^/]*[.]js|[^/]*[.]wasm|[^/]*[.]wasm[.]map)$")

if(VTX3_UI_DIST_DIR)
  get_filename_component(vtx3_dist "${VTX3_UI_DIST_DIR}" ABSOLUTE)
  file(GLOB_RECURSE vtx3_dist_files CONFIGURE_DEPENDS "${vtx3_dist}/*")
  add_custom_command(
    OUTPUT "${VTX3_UI_ZIP}"
    COMMAND "${CMAKE_COMMAND}" -DDIST=${vtx3_dist} -DOUT=${VTX3_UI_ZIP} "-DEXCLUDE_REGEX=${VTX3_UI_WEB_ONLY}"
            -P "${VTX3_PACK_UI}"
    WORKING_DIRECTORY "${vtx3_dist}"
    DEPENDS ${vtx3_dist_files} "${VTX3_PACK_UI}"
    COMMENT "Packing the prebuilt UI bundle ${vtx3_dist}"
    VERBATIM)
else()
  find_program(VTX3_NPM NAMES npm.cmd npm)
  if(NOT VTX3_NPM)
    message(FATAL_ERROR "npm (Node >= 22.12) is needed to build the UI bundle; install Node.js or set "
                        "VTX3_UI_DIST_DIR to a built ui/dist directory")
  endif()
  set(vtx3_root "${PROJECT_SOURCE_DIR}")
  file(GLOB_RECURSE vtx3_ui_inputs CONFIGURE_DEPENDS
    "${vtx3_root}/ui/src/*"
    "${vtx3_root}/ui/public/*")
  list(APPEND vtx3_ui_inputs
    "${vtx3_root}/ui/index.html" "${vtx3_root}/ui/vite.config.ts" "${vtx3_root}/ui/svelte.config.js"
    "${vtx3_root}/ui/tsconfig.json")
  set(vtx3_npm_stamp "${vtx3_root}/node_modules/.package-lock.json")
  add_custom_command(
    OUTPUT "${vtx3_npm_stamp}"
    COMMAND "${VTX3_NPM}" ci --no-audit --no-fund
    WORKING_DIRECTORY "${vtx3_root}"
    DEPENDS "${vtx3_root}/package.json" "${vtx3_root}/package-lock.json"
    COMMENT "npm ci (UI build dependencies)"
    VERBATIM)
  add_custom_command(
    OUTPUT "${VTX3_UI_ZIP}"
    COMMAND "${VTX3_NPM}" run build
    COMMAND "${CMAKE_COMMAND}" -E chdir "${vtx3_root}/ui/dist"
            "${CMAKE_COMMAND}" -DDIST=${vtx3_root}/ui/dist -DOUT=${VTX3_UI_ZIP} "-DEXCLUDE_REGEX=${VTX3_UI_WEB_ONLY}"
            -P "${VTX3_PACK_UI}"
    WORKING_DIRECTORY "${vtx3_root}"
    DEPENDS "${vtx3_npm_stamp}" ${vtx3_ui_inputs} "${VTX3_PACK_UI}"
    COMMENT "Building the UI bundle (npm run build -> ui/dist)"
    VERBATIM)
endif()

juce_add_binary_data(vtx3_ui_data
  NAMESPACE vtx3_ui
  HEADER_NAME Vtx3UiData.h
  SOURCES "${VTX3_UI_ZIP}")

# ---------------------------------------------------------------------------------------------------------
# The plugin. The juce_add_plugin block is SPEC §9.3 verbatim; JUCE builds AU on macOS only.
juce_add_plugin(VTX3
    PRODUCT_NAME "VTX-3"  PLUGIN_NAME "VTX-3"  VERSION 0.1.0
    COMPANY_NAME "Marco Funk"  COMPANY_COPYRIGHT "© 2026 Marco Funk"
    BUNDLE_ID com.marcofunk.vtx3
    PLUGIN_MANUFACTURER_CODE Mfnk  PLUGIN_CODE Vtx3
    DESCRIPTION "Virtual divide-down drawbar organ"
    FORMATS Standalone VST3 AU  IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth  AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEBVIEW2 TRUE  NEEDS_WEB_BROWSER TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE  HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)

# Sources shared by the plugin and vtx3_plugin_tests (everything except the standalone app entry point).
set(VTX3_PLUGIN_SHARED_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/HostParams.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Processor.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Editor.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/UiResources.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Zoom.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/StateFile.cpp"
  )
set(VTX3_PLUGIN_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Test builds (default: when VTX3_BUILD_TESTS is ON) honour two environment variables in the standalone;
# release builds ignore both: VTX3_STATE_DIR (R-D2: the state directory, also holding the device settings
# file) and VTX3_LAUNCH_CHECK_MS (log window/UI/audio status to stdout, then quit cleanly after N ms).
option(VTX3_STANDALONE_TEST_BUILD "Standalone honours VTX3_STATE_DIR and VTX3_LAUNCH_CHECK_MS (test builds)"
       ${VTX3_BUILD_TESTS})

# Compile definitions of every target that compiles the plugin sources.
set(VTX3_PLUGIN_DEFINITIONS
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
  JUCE_MODAL_LOOPS_PERMITTED=0
  VTX3_STANDALONE_TEST_BUILD=$<BOOL:${VTX3_STANDALONE_TEST_BUILD}>
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>
  )
set(VTX3_PLUGIN_JUCE_MODULES
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_audio_devices
  juce::juce_gui_extra
  )

target_sources(VTX3 PRIVATE ${VTX3_PLUGIN_SHARED_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/src/StandaloneApp.cpp")
target_include_directories(VTX3 PRIVATE "${VTX3_PLUGIN_INCLUDE_DIR}")
target_compile_definitions(VTX3 PUBLIC ${VTX3_PLUGIN_DEFINITIONS})
target_compile_features(VTX3 PRIVATE cxx_std_17)
target_link_libraries(VTX3
  PRIVATE
    vtx3_core
    vtx3_ui_data
    ${VTX3_PLUGIN_JUCE_MODULES}
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(VTX3_BUILD_TESTS)
  add_subdirectory("${PROJECT_SOURCE_DIR}/tests/plugin" "${CMAKE_BINARY_DIR}/tests/plugin")
  add_subdirectory("${PROJECT_SOURCE_DIR}/tests/aliasing" "${CMAKE_BINARY_DIR}/tests/aliasing")
  # AudioPluginsCore's pluginval test of the VST3 (strictness TEMPLATE_PLUGINVAL_STRICTNESS, default 10).
  # tools/run_pluginval.sh remains the AC-PL1 check and also covers the AU.
  template_add_pluginval_tests(VTX3)
endif()
