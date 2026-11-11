// Core-side text (R-P3, §4.3, §5.3). Zero stubs with the final interface; filled by slice S6.
#include "vcx3/text.h"

namespace vcx3::text {

int normaliseName(const char* bytes, std::size_t len, char out[kNameMaxChars]) {
  (void)bytes;
  (void)len;
  (void)out;
  return 0;
}

std::string tooltip(Param, int, int) { return {}; }
std::string selectorButtonTooltip(Param, int, int) { return {}; }
std::string shownValue(Param, int) { return {}; }
std::string hostValue(Param, int, int) { return {}; }
std::string trimDisplay(Param, int) { return {}; }
std::string settingDisplay(Param, int) { return {}; }
bool parseTyped(Param, std::string_view, int&) { return false; }
std::string noticeText(NoticeKind, int) { return {}; }
std::string shortenFileName(std::string_view fileName) { return std::string(fileName); }
std::string notVcx3File(std::string_view) { return {}; }
std::string couldNotRead(std::string_view) { return {}; }
std::string loadedFile(std::string_view) { return {}; }
std::string bankLoadedFrom(std::string_view) { return {}; }
std::string couldNotWrite(std::string_view) { return {}; }
std::string couldNotSaveState(std::string_view) { return {}; }

}  // namespace vcx3::text
