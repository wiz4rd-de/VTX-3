# cmake -DDIST=<ui/dist> -DOUT=<zip> [-DEXCLUDE_REGEX=<regex>] -P pack_ui.cmake
# Packs the built UI bundle into one zip archive with paths relative to the bundle root (index.html,
# assets/...); paths matching EXCLUDE_REGEX (plugin/CMakeLists.txt: the web-only files) are left out. The zip is embedded into the plugin binary with juce_add_binary_data and served to the
# WebBrowserComponent by the resource provider (SPEC §9.4: no HTTP server, no file paths outside the binary).
if(NOT DIST OR NOT OUT)
  message(FATAL_ERROR "pack_ui.cmake: DIST and OUT are required")
endif()
if(NOT EXISTS "${DIST}/index.html")
  message(FATAL_ERROR "pack_ui.cmake: ${DIST}/index.html is missing; build the UI first (npm ci && npm run build)")
endif()

file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${DIST}" "${DIST}/*")
list(SORT files)
set(excluded "")
if(EXCLUDE_REGEX)
  set(excluded ${files})
  list(FILTER excluded INCLUDE REGEX "${EXCLUDE_REGEX}")
  list(FILTER files EXCLUDE REGEX "${EXCLUDE_REGEX}")
endif()
# AC-SC3: the bundle never carries raster images.
foreach(f IN LISTS files)
  if(f MATCHES "\\.(png|jpe?g|gif|webp|bmp)$")
    message(FATAL_ERROR "pack_ui.cmake: raster file ${f} in the UI bundle")
  endif()
endforeach()

get_filename_component(out_dir "${OUT}" DIRECTORY)
file(MAKE_DIRECTORY "${out_dir}")
set(tmp "${OUT}.tmp")
file(REMOVE "${tmp}")
# file(ARCHIVE_CREATE) stores PATHS as given, relative to the working directory of this script, which the
# caller sets to DIST. MTIME keeps the archive reproducible.
file(ARCHIVE_CREATE OUTPUT "${tmp}" PATHS ${files} FORMAT zip MTIME 0)
file(RENAME "${tmp}" "${OUT}")
list(LENGTH files n)
list(LENGTH excluded n_excluded)
message(STATUS "VTX-3 UI bundle: ${n} files -> ${OUT} (${n_excluded} excluded)")
