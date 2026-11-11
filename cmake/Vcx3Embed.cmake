# vcx3_embed_text(<target> <symbol> <file>)
# Embeds a text file as `extern const char <symbol>[]` (NUL-terminated) and `extern const unsigned long
# <symbol>_size` in a generated C++ source added to <target>. Works the same for native and Emscripten builds,
# so test data never depends on the file system at run time.
function(vcx3_embed_text target symbol file)
  get_filename_component(abs "${file}" ABSOLUTE)
  set(out "${CMAKE_CURRENT_BINARY_DIR}/embedded/${target}_${symbol}.cpp")
  add_custom_command(
    OUTPUT "${out}"
    COMMAND ${CMAKE_COMMAND} -DIN=${abs} -DOUT=${out} -DSYMBOL=${symbol}
            -P "${VCX3_EMBED_SCRIPT}"
    DEPENDS "${abs}" "${VCX3_EMBED_SCRIPT}"
    COMMENT "Embedding ${file}"
    VERBATIM)
  target_sources(${target} PRIVATE "${out}")
endfunction()

set(VCX3_EMBED_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/Vcx3EmbedScript.cmake" CACHE INTERNAL "")
