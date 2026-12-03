#pragma once

#include <cstdint>
#include <cstring>

namespace lily_menu {
// Compact 5×7 uppercase font for the connection instructions.
constexpr char characters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./: ";
constexpr uint8_t font[][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
    {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
    {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
    {14, 4, 4, 4, 4, 4, 14}, {7, 2, 2, 2, 18, 18, 12},
    {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17},
    {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
    {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30}, {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},
    {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31},
    {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
    {14, 17, 1, 2, 4, 8, 31}, {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2}, {31, 16, 16, 30, 1, 1, 30},
    {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
    {0, 0, 0, 31, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 4},
    {1, 2, 2, 4, 8, 8, 16}, {0, 0, 4, 0, 4, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
};
static_assert(sizeof(characters) - 1 == sizeof(font) / sizeof(font[0]));

constexpr int size = 240;
constexpr int margin = 14;
constexpr uint16_t background = 0x0842;
constexpr uint16_t primary = 0xEFBF;
constexpr uint16_t accent = 0xA7F2;
constexpr uint16_t muted = 0x94AB;

template <typename Display>
void text(Display &display, int y, const char *label, uint16_t color, int scale = 1,
          int left = margin, uint16_t backdrop = background) {
  static uint16_t pixels[(size - margin * 2) * 14];
  const int width = static_cast<int>(std::strlen(label)) * 6 * scale;
  if (scale < 1 || scale > 2 || width < 1 || width > size - margin * 2 ||
      left < 0 || left + width > size) {
    return;
  }
  for (int row = 0; row < 7 * scale; ++row) {
    for (int x = 0; x < width; ++x) {
      char letter = label[x / (6 * scale)];
      if (letter >= 'a' && letter <= 'z') {
        letter -= 'a' - 'A';
      }
      const char *match = std::strchr(characters, letter);
      const uint8_t mask = match ? font[match - characters][row / scale] : 0;
      pixels[row * width + x] = (mask & (16 >> (x / scale % 6))) ? color : backdrop;
    }
  }
  display.drawRGBBitmap(left, y, pixels, width, 7 * scale);
}
}  // namespace lily_menu
