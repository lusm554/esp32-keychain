#pragma once

#ifdef ESP32_BROWSER_PREVIEW
namespace preview {
int loadPalette();
bool savePalette(int palette);
}
#else

#include <CoreFoundation/CoreFoundation.h>

namespace preview {
inline CFStringRef paletteDomain() {
  return CFSTR("local.esp32-keychain.preview");
}

inline int loadPalette() {
  Boolean valid = false;
  const auto value = CFPreferencesGetAppIntegerValue(CFSTR("LilyPalette"), paletteDomain(), &valid);
  return valid && value >= 0 && value <= 255 ? static_cast<int>(value) : 0;
}

inline bool savePalette(int palette) {
  auto value = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &palette);
  CFPreferencesSetAppValue(CFSTR("LilyPalette"), value, paletteDomain());
  CFRelease(value);
  return CFPreferencesAppSynchronize(paletteDomain());
}
}  // namespace preview

#endif
