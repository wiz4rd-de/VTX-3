// Registration and bank files (§4.5, R-D5): reading, canonical writing and export names. Implemented in
// core/panel/files.cpp (slice S7). Not used on the audio thread.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "vtx3/state.h"

namespace vtx3::files {

enum class FileKind { Registration, Bank, Unknown };

constexpr std::size_t kMaxFileBytes = 1024 * 1024;   // 1 MiB (§4.5)
constexpr const char* kBankExportName = "VTX-3 bank.vtx3bank";

// By extension, case-insensitive: `.vtx3` -> Registration, `.vtx3bank` -> Bank, anything else Unknown.
FileKind kindFromName(std::string_view fileName);

struct ParseResult {
  bool ok = false;                       // false: malformed -> notice "Not a VTX-3 file: <file name>"
  FileKind kind = FileKind::Unknown;
  NamedRegistration reg{};               // kind == Registration
  NamedRegistration bank[kNumSlots]{};   // kind == Bank
};

// Applies every §4.5 reading rule (size, UTF-8 with optional BOM, keys, ranges, integers, names normalised).
ParseResult parse(std::string_view fileName, const uint8_t* bytes, std::size_t len);

// Canonical form (§4.5), byte-exact.
std::string writeRegistration(const NamedRegistration& r);
std::string writeBank(const NamedRegistration (&bank)[kNumSlots]);

// §4.5 export name of a registration (`GOSPEL 1.vtx3`, `registration.vtx3`, `con_.vtx3`).
std::string registrationExportName(const NamedRegistration& panel);

}  // namespace vtx3::files
