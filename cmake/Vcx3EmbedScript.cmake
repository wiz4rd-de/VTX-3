# Script mode helper for vcx3_embed_text(): IN, OUT, SYMBOL.
file(READ "${IN}" hex HEX)
string(LENGTH "${hex}" hexlen)
math(EXPR size "${hexlen} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
string(REGEX REPLACE "(0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f],0x[0-9a-f][0-9a-f])"
       "\\1\n" bytes "${bytes}")
# Bytes above 0x7F do not fit a signed `char` as plain integer literals (a narrowing error where char is
# signed: x86, Apple arm64, MSVC); the functional cast keeps every byte's bits on every platform.
string(REPLACE "0x" "char(0x" bytes "${bytes}")
string(REPLACE "," ")," bytes "${bytes}")
file(WRITE "${OUT}"
  "// Generated from ${IN}; do not edit.\n"
  "extern const char ${SYMBOL}[];\n"
  "extern const unsigned long ${SYMBOL}_size;\n"
  "const char ${SYMBOL}[] = {\n${bytes}0x00};\n"
  "const unsigned long ${SYMBOL}_size = ${size}UL;\n")
