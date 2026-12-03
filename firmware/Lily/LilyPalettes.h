#pragma once

#include <cstdint>

#include "LilyFrames.h"

namespace lily_palettes {
constexpr uint16_t rgb565(uint32_t rgb) {
  return ((rgb >> 19) << 11) | (((rgb >> 10) & 63) << 5) | ((rgb >> 3) & 31);
}

constexpr uint16_t lavender[] = {
    rgb565(0x482863), rgb565(0x8256AB), rgb565(0xB393DF), rgb565(0xEAD3FF),
    rgb565(0x361D60), rgb565(0x64449D), rgb565(0x9476D5), rgb565(0xD4B8FF),
    rgb565(0x3B4269), rgb565(0x657AB0), rgb565(0xA2AFE7), rgb565(0xD5DFFF),
    rgb565(0x45214D), rgb565(0x833D86), rgb565(0xB778BC), rgb565(0xF9B8EB),
    rgb565(0x64265A), rgb565(0xAE5697), rgb565(0xDC90C9), rgb565(0xFFD4F5),
    rgb565(0x664F83), rgb565(0xA999BC), rgb565(0xDBCDED), rgb565(0xF6ECFF),
    rgb565(0x385460), rgb565(0x719AA0), rgb565(0xA5CDD7), rgb565(0xDEFAFF),
};

constexpr uint16_t amber[] = {
    rgb565(0x663B26), rgb565(0xAF6536), rgb565(0xE39953), rgb565(0xFFCE8D),
    rgb565(0x761D22), rgb565(0xBB3A30), rgb565(0xF46B47), rgb565(0xFFA578),
    rgb565(0x704D22), rgb565(0xBD862F), rgb565(0xF7C755), rgb565(0xFFF0A2),
    rgb565(0x5D2130), rgb565(0x92394A), rgb565(0xC95B62), rgb565(0xF89B8F),
    rgb565(0x793A29), rgb565(0xC06C49), rgb565(0xF79C76), rgb565(0xFFD2A0),
    rgb565(0x8E6650), rgb565(0xD0A680), rgb565(0xF3D0A3), rgb565(0xFFF1CF),
    rgb565(0x5B4D2B), rgb565(0x917A4C), rgb565(0xC9AB72), rgb565(0xFFE2A3),
};

constexpr int firstPetal = 8;
static_assert(sizeof(lavender) == sizeof(amber));
static_assert(sizeof(lavender) / sizeof(lavender[0]) + firstPetal ==
              sizeof(lily_frames::palette) / sizeof(lily_frames::palette[0]));

inline uint16_t color(int palette, int index) {
  if (index >= firstPetal) {
    if (palette == 1) {
      return lavender[index - firstPetal];
    }
    if (palette == 2) {
      return amber[index - firstPetal];
    }
  }
  return lily_frames::palette[index];
}
}  // namespace lily_palettes
