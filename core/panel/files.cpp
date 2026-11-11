// Registration and bank files (§4.5). Zero stubs with the final interface; filled by slice S7.
#include "vcx3/files.h"

namespace vcx3::files {

FileKind kindFromName(std::string_view) { return FileKind::Unknown; }

ParseResult parse(std::string_view, const uint8_t*, std::size_t) { return {}; }

std::string writeRegistration(const NamedRegistration&) { return {}; }

std::string writeBank(const NamedRegistration (&)[kNumSlots]) { return {}; }

std::string registrationExportName(const NamedRegistration&) { return {}; }

}  // namespace vcx3::files
