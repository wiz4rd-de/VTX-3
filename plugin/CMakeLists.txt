# VCX3 plugin (VST3, AU on macOS) and standalone app (SPEC §9.2, §9.3, §9.4). Added by the root CMakeLists.txt
# when VCX3_BUILD_PLUGIN is ON, after third_party/JUCE (JUCE 9.0.5, unmodified).
#
# macOS universal binaries: configure with -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" (CI); a local build may
# use the host architecture only.

# ---------------------------------------------------------------------------------------------------------
# Windows: the WebView2 SDK (static loader, NEEDS_WEBVIEW2) is fetched by the build from nuget.org, pinned by
# version and SHA-256, and handed to JUCE's FindWebView2 through JUCE_WEBVIEW2_PACKAGE_LOCATION.
set(VCX3_WEBVIEW2_VERSION "1.0.3485.44")
set(VCX3_WEBVIEW2_SHA256 "bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e")
if(WIN32)
  set(vcx3_wv2_root "${CMAKE_BINARY_DIR}/_deps/webview2")
  set(vcx3_wv2_dir "${vcx3_wv2_root}/Microsoft.Web.WebView2.${VCX3_WEBVIEW2_VERSION}")
  if(NOT EXISTS "${vcx3_wv2_dir}/build/native/include/WebView2.h")
    set(vcx3_wv2_pkg "${vcx3_wv2_root}/Microsoft.Web.WebView2.${VCX3_WEBVIEW2_VERSION}.nupkg")
    file(DOWNLOAD
      "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${VCX3_WEBVIEW2_VERSION}"
      "${vcx3_wv2_pkg}"
      EXPECTED_HASH SHA256=${VCX3_WEBVIEW2_SHA256}
      TLS_VERIFY ON
      STATUS vcx3_wv2_status)
    list(GET vcx3_wv2_status 0 vcx3_wv2_code)
    if(NOT vcx3_wv2_code EQUAL 0)
      message(FATAL_ERROR "Could not download the WebView2 SDK ${VCX3_WEBVIEW2_VERSION}: ${vcx3_wv2_status}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${vcx3_wv2_pkg}" DESTINATION "${vcx3_wv2_dir}")
  endif()
  set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${vcx3_wv2_root}")
endif()

# ---------------------------------------------------------------------------------------------------------
# The UI bundle. By default the build runs `npm ci` (when package-lock.json changes) and `npm run build` at
# the repository root (Vite root ui/, output ui/dist), then packs ui/dist into one zip that is embedded with
# juce_add_binary_data. VCX3_UI_DIST_DIR points the build at an already built bundle instead (no npm).
set(VCX3_UI_DIST_DIR "" CACHE PATH "Prebuilt UI bundle (a ui/dist directory); empty = build ui/ with npm")
set(VCX3_UI_ZIP "${CMAKE_CURRENT_BINARY_DIR}/ui/ui_bundle.zip")
set(VCX3_PACK_UI "${CMAKE_CURRENT_SOURCE_DIR}/cmake/pack_ui.cmake")
# Web-only files are not embedded: web/build.sh writes the WASM core with its Audio Worklet glue
# (vcx3-core.js, vcx3-core.wasm, a .wasm.map) and the page module (vcx3-web*.js) into ui/public/, and Vite copies
# ui/public/ into the root of ui/dist. The desktop editor runs the core natively and never loads them. A
# regular expression over the paths inside ui/dist (no backslashes or semicolons: it passes through the shell).
set(VCX3_UI_WEB_ONLY "^(vcx3-core[.][^/]*|vcx3-web[^/]*[.]js|[^/]*[.]wasm|[^/]*[.]wasm[.]map)$")

if(VCX3_UI_DIST_DIR)
  get_filename_component(vcx3_dist "${VCX3_UI_DIST_DIR}" ABSOLUTE)
  file(GLOB_RECURSE vcx3_dist_files CONFIGURE_DEPENDS "${vcx3_dist}/*")
  add_custom_command(
    OUTPUT "${VCX3_UI_ZIP}"
    COMMAND "${CMAKE_COMMAND}" -DDIST=${vcx3_dist} -DOUT=${VCX3_UI_ZIP} "-DEXCLUDE_REGEX=${VCX3_UI_WEB_ONLY}"
            -P "${VCX3_PACK_UI}"
    WORKING_DIRECTORY "${vcx3_dist}"
    DEPENDS ${vcx3_dist_files} "${VCX3_PACK_UI}"
    COMMENT "Packing the prebuilt UI bundle ${vcx3_dist}"
    VERBATIM)
else()
  find_program(VCX3_NPM NAMES npm.cmd npm)
  if(NOT VCX3_NPM)
    message(FATAL_ERROR "npm (Node >= 22.12) is needed to build the UI bundle; install Node.js or set "
                        "VCX3_UI_DIST_DIR to a built ui/dist directory")
  endif()
  set(vcx3_root "${PROJECT_SOURCE_DIR}")
  file(GLOB_RECURSE vcx3_ui_inputs CONFIGURE_DEPENDS
    "${vcx3_root}/ui/src/*"
    "${vcx3_root}/ui/public/*")
  list(APPEND vcx3_ui_inputs
    "${vcx3_root}/ui/index.html" "${vcx3_root}/ui/vite.config.ts" "${vcx3_root}/ui/svelte.config.js"
    "${vcx3_root}/ui/tsconfig.json")
  set(vcx3_npm_stamp "${vcx3_root}/node_modules/.package-lock.json")
  add_custom_command(
    OUTPUT "${vcx3_npm_stamp}"
    COMMAND "${VCX3_NPM}" ci --no-audit --no-fund
    WORKING_DIRECTORY "${vcx3_root}"
    DEPENDS "${vcx3_root}/package.json" "${vcx3_root}/package-lock.json"
    COMMENT "npm ci (UI build dependencies)"
    VERBATIM)
  add_custom_command(
    OUTPUT "${VCX3_UI_ZIP}"
    COMMAND "${VCX3_NPM}" run build
    COMMAND "${CMAKE_COMMAND}" -E chdir "${vcx3_root}/ui/dist"
            "${CMAKE_COMMAND}" -DDIST=${vcx3_root}/ui/dist -DOUT=${VCX3_UI_ZIP} "-DEXCLUDE_REGEX=${VCX3_UI_WEB_ONLY}"
            -P "${VCX3_PACK_UI}"
    WORKING_DIRECTORY "${vcx3_root}"
    DEPENDS "${vcx3_npm_stamp}" ${vcx3_ui_inputs} "${VCX3_PACK_UI}"
    COMMENT "Building the UI bundle (npm run build -> ui/dist)"
    VERBATIM)
endif()

juce_add_binary_data(vcx3_ui_data
  NAMESPACE vcx3_ui
  HEADER_NAME Vcx3UiData.h
  SOURCES "${VCX3_UI_ZIP}")

# ---------------------------------------------------------------------------------------------------------
# The plugin. The juce_add_plugin block is SPEC §9.3 verbatim; JUCE builds AU on macOS only.
juce_add_plugin(VCX3
    PRODUCT_NAME "VCX3"  PLUGIN_NAME "VCX3"  VERSION 0.1.0
    COMPANY_NAME "Marco Funk"  COMPANY_COPYRIGHT "© 2026 Marco Funk"
    BUNDLE_ID com.marcofunk.vcx3
    PLUGIN_MANUFACTURER_CODE Mfnk  PLUGIN_CODE Vcx3
    DESCRIPTION "Virtual divide-down drawbar organ"
    FORMATS Standalone VST3 AU  IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth  AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEBVIEW2 TRUE  NEEDS_WEB_BROWSER TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE  HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)

# Sources shared by the plugin and vcx3_plugin_tests (everything except the standalone app entry point).
set(VCX3_PLUGIN_SHARED_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/HostParams.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Processor.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Editor.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/UiResources.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/Zoom.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/StateFile.cpp"
  )
set(VCX3_PLUGIN_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Test builds (default: when VCX3_BUILD_TESTS is ON) honour two environment variables in the standalone;
# release builds ignore both: VCX3_STATE_DIR (R-D2: the state directory, also holding the device settings
# file) and VCX3_LAUNCH_CHECK_MS (log window/UI/audio status to stdout, then quit cleanly after N ms).
option(VCX3_STANDALONE_TEST_BUILD "Standalone honours VCX3_STATE_DIR and VCX3_LAUNCH_CHECK_MS (test builds)"
       ${VCX3_BUILD_TESTS})

# Compile definitions of every target that compiles the plugin sources.
set(VCX3_PLUGIN_DEFINITIONS
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
  JUCE_MODAL_LOOPS_PERMITTED=0
  VCX3_STANDALONE_TEST_BUILD=$<BOOL:${VCX3_STANDALONE_TEST_BUILD}>
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>
  )
set(VCX3_PLUGIN_JUCE_MODULES
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_audio_devices
  juce::juce_gui_extra
  )

target_sources(VCX3 PRIVATE ${VCX3_PLUGIN_SHARED_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/src/StandaloneApp.cpp")
target_include_directories(VCX3 PRIVATE "${VCX3_PLUGIN_INCLUDE_DIR}")
target_compile_definitions(VCX3 PUBLIC ${VCX3_PLUGIN_DEFINITIONS})
target_compile_features(VCX3 PRIVATE cxx_std_17)
target_link_libraries(VCX3
  PRIVATE
    vcx3_core
    vcx3_ui_data
    ${VCX3_PLUGIN_JUCE_MODULES}
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(VCX3_BUILD_TESTS)
  add_subdirectory("${PROJECT_SOURCE_DIR}/tests/plugin" "${CMAKE_BINARY_DIR}/tests/plugin")
endif()
