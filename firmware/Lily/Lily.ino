#ifdef ESP32_PREVIEW
#include "ArduinoPreview.h"
#else
#include <Adafruit_ST7789.h>
#endif

#include "LilyFrames.h"

namespace {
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

// Masks for space, period, colon, plus, star, o, x, percent, hash and @.
constexpr uint8_t glyphs[][5] = {
    {0, 0, 0, 0, 0}, {0, 0, 0, 0, 2}, {0, 2, 0, 2, 0},
    {0, 2, 7, 2, 0}, {0, 10, 4, 10, 0}, {0, 6, 9, 9, 6},
    {0, 9, 6, 6, 9}, {9, 2, 4, 8, 9}, {5, 15, 5, 15, 5},
    {6, 9, 11, 8, 7},
};

Adafruit_ST7789 screen(-1, D0, D1);
uint16_t currentCells[rows][columns];
uint16_t previousCells[rows][columns];
uint16_t stripPixels[width * cellHeight];
uint32_t started;
int shown = -1;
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

void drawStrip(int y, int first, int end) {
  const int stripWidth = (end - first) * cellWidth;
  for (int x = first; x < end; ++x) {
    const uint16_t cell = currentCells[y][x];
    const auto &glyph = glyphs[cell >> 6];
    const uint16_t ink = lily_frames::palette[cell & 63];
    auto *pixel = stripPixels + (x - first) * cellWidth;
    for (int row = 0; row < cellHeight; ++row, pixel += stripWidth) {
      const uint8_t mask = row < 5 ? glyph[row] : 0;
      for (int column = 0; column < cellWidth; ++column) {
        pixel[column] = (mask & (8 >> column)) ? ink : ST77XX_BLACK;
      }
    }
    previousCells[y][x] = cell;
  }
  const int xPixels = left + first * cellWidth;
  const int yPixels = top + y * cellHeight;
#ifdef ESP32_PREVIEW
  screen.drawRGBBitmap(xPixels, yPixels, stripPixels, stripWidth, cellHeight);
#else
  screen.setAddrWindow(xPixels, yPixels, stripWidth, cellHeight);
  screen.writePixels(stripPixels, stripWidth * cellHeight);
#endif
}

void renderFrame(int frame) {
  decodeFrame(frame);
#ifdef ESP32_PREVIEW
  preview::beginFrame();
#else
  screen.startWrite();
#endif
  for (int y = 0; y < rows; ++y) {
    int x = 0;
    while (x < columns) {
      if (currentCells[y][x] == previousCells[y][x]) {
        ++x;
        continue;
      }

      const int first = x;
      int last = x++;
      // Bridge one unchanged cell to keep small writes together.
      while (x < columns && x - last <= 2) {
        if (currentCells[y][x] != previousCells[y][x]) {
          last = x;
        }
        ++x;
      }
      drawStrip(y, first, last + 1);
    }
  }
#ifdef ESP32_PREVIEW
  preview::endFrame();
#else
  screen.endWrite();
#endif
}
}  // namespace

void setup() {
  screen.init(screenSize, screenSize, SPI_MODE3);
  screen.setSPISpeed(10000000);
  screen.fillScreen(ST77XX_BLACK);
  started = millis();
}

void loop() {
  const uint32_t time = (static_cast<uint32_t>(millis()) - started) % animationMs;
  const int frame = time * lily_frames::fps / 1000;
  if (frame != shown) {
    renderFrame(frame);
    shown = frame;
  }
#ifndef ESP32_PREVIEW
  delay(1);
#endif
}
