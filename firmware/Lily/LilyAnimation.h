#pragma once

#include "LilyFrames.h"
#include "LilyPalettes.h"
#include "LilyTiming.h"

#ifdef ESP32_PREVIEW
#include "ArduinoPreview.h"
#else
#include <Adafruit_ST7789.h>
#endif

#include <cstring>

namespace lily_animation {
constexpr int screenSize = 240;
constexpr int cellWidth = 5;
constexpr int cellHeight = 6;
constexpr int columns = lily_frames::columns;
constexpr int rows = lily_frames::rows;
constexpr int width = columns * cellWidth;
constexpr int height = rows * cellHeight;
constexpr int left = (screenSize - width) / 2;
constexpr int top = (screenSize - height) / 2;
constexpr uint32_t animationMs = lily_frames::count * 1000 / lily_frames::fps;
constexpr uint32_t flowerPeriodMs = 10000;
// Match the bloom and fade in the generated animation.
constexpr uint32_t visiblePetalsMs = 2200;
constexpr uint32_t openBouquetMs = 4300;
constexpr uint32_t fadeMs = 6650;
static_assert(animationMs <= flowerPeriodMs);
static_assert(visiblePetalsMs < openBouquetMs && openBouquetMs < fadeMs && fadeMs < animationMs);

// Masks for space, period, colon, plus, star, o, x, percent, hash and @.
constexpr uint8_t glyphs[][5] = {
    {0, 0, 0, 0, 0}, {0, 0, 0, 0, 2}, {0, 2, 0, 2, 0},
    {0, 2, 7, 2, 0}, {0, 10, 4, 10, 0}, {0, 6, 9, 9, 6},
    {0, 9, 6, 6, 9}, {9, 2, 4, 8, 9}, {5, 15, 5, 15, 5},
    {6, 9, 11, 8, 7},
};

class Player {
 public:
  explicit Player(Adafruit_ST7789 &display) : screen(display) {}

  void restart() {
    screen.fillScreen(ST77XX_BLACK);
    std::memset(previousCells, 0, sizeof(previousCells));
    shown = -1;
    started = millis();
  }

  void showPalette() {
    const auto now = static_cast<uint32_t>(millis());
    const uint32_t time = (now - started) % flowerPeriodMs;
    if (shown < 0 || time < visiblePetalsMs || time >= fadeMs) {
      started = now - openBouquetMs;
    }
  }

  void update(int palette) {
    const uint32_t elapsed = static_cast<uint32_t>(millis()) - started;
    if (elapsed >= flowerPeriodMs) {
      started += elapsed / flowerPeriodMs * flowerPeriodMs;
    }
    const uint32_t time = elapsed % flowerPeriodMs;
    const int frame = time < animationMs ? time * lily_frames::fps / 1000
                                         : lily_frames::count - 1;
    if (frame != shown || palette != shownPalette) {
      const int skipped = frame > shown ? frame - shown - 1 : 0;
      renderFrame(frame, palette, skipped);
      shown = frame;
      shownPalette = palette;
    }
  }

 private:
  Adafruit_ST7789 &screen;
  uint16_t currentCells[rows][columns]{};
  uint16_t previousCells[rows][columns]{};
  uint16_t stripPixels[width * cellHeight]{};
  uint32_t started = 0;
  int shown = -1;
  int shownPalette = 0;
  int decoded = -1;

  void decodeFrame(int frame) {
    const int key = frame - frame % lily_frames::keyInterval;
    const int first = decoded >= key && decoded <= frame ? decoded + 1 : key;
    for (int i = first; i <= frame; ++i) {
      int cellIndex = 0;
      const auto end = lily_frames::offsets[i + 1];
      for (auto run = lily_frames::offsets[i]; run < end; ++run) {
        const uint16_t record = lily_frames::runs[run];
        if (record & 0x8000) {
          cellIndex += record & 0x7FFF;
          continue;
        }

        const uint16_t cell = record & 0x03FF;
        const int length = (record >> 10) + 1;
        for (int j = 0; j < length; ++j, ++cellIndex) {
          currentCells[cellIndex / columns][cellIndex % columns] = cell;
        }
      }
    }
    decoded = frame;
  }

  void drawStrip(int y, int first, int end, int palette, lily_timing::Frame &timing) {
    const int stripWidth = (end - first) * cellWidth;
    for (int x = first; x < end; ++x) {
      const uint16_t cell = currentCells[y][x];
      const auto &glyph = glyphs[cell >> 6];
      const uint16_t ink = lily_palettes::color(palette, cell & 63);
      for (int row = 0; row < cellHeight; ++row) {
        auto *pixel = stripPixels + row * stripWidth + (x - first) * cellWidth;
        const uint8_t mask = row < 5 ? glyph[row] : 0;
        for (int column = 0; column < cellWidth; ++column) {
          pixel[column] = (mask & (8 >> column)) ? ink : ST77XX_BLACK;
        }
      }
      previousCells[y][x] = cell;
    }
    const int xPixels = left + first * cellWidth;
    const int yPixels = top + y * cellHeight;
    timing.beginSpi();
#ifdef ESP32_PREVIEW
    screen.drawRGBBitmap(xPixels, yPixels, stripPixels, stripWidth, cellHeight);
#else
    screen.setAddrWindow(xPixels, yPixels, stripWidth, cellHeight);
    screen.writePixels(stripPixels, stripWidth * cellHeight);
#endif
    timing.endSpi();
  }

  void renderFrame(int frame, int palette, int skipped) {
    lily_timing::Frame timing;
    decodeFrame(frame);
#ifdef ESP32_PREVIEW
    preview::beginFrame();
#else
    timing.beginSpi();
    screen.startWrite();
    timing.endSpi();
#endif
    const bool paletteChanged = palette != shownPalette;
    for (int y = 0; y < rows; ++y) {
      const auto changed = [&](int x) {
        const uint16_t cell = currentCells[y][x];
        return cell != previousCells[y][x] ||
               (paletteChanged && (cell & 63) >= lily_palettes::firstPetal);
      };
      int x = 0;
      while (x < columns) {
        if (!changed(x)) {
          ++x;
          continue;
        }

        const int first = x;
        int last = x++;
        // Bridge one unchanged cell to keep small writes together.
        while (x < columns && x - last <= 2) {
          if (changed(x)) {
            last = x;
          }
          ++x;
        }
        drawStrip(y, first, last + 1, palette, timing);
      }
    }
#ifdef ESP32_PREVIEW
    preview::endFrame();
#else
    timing.beginSpi();
    screen.endWrite();
    timing.endSpi();
#endif
    timing.finish(frame, skipped);
  }
};
}  // namespace lily_animation
