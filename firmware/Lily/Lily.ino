#ifdef ESP32_PREVIEW
#include "ArduinoPreview.h"
#include "PreviewHttp.h"
#else
#include <Adafruit_ST7789.h>
#include <WebServer.h>
#include <WiFi.h>
#endif

#include "LilyFrames.h"
#include "LilyMenu.h"

#include <cstdio>
#include <cstring>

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
constexpr uint32_t flowerPeriodMs = 10000;
static_assert(animationMs <= flowerPeriodMs);

enum class Mode { Flower, Wifi, WifiError };
Mode mode = Mode::Flower;

#ifndef ESP32_PREVIEW
constexpr int bootPin = 0;
constexpr uint32_t debounceMs = 35;
constexpr char wifiName[] = "FLOWER-KEYCHAIN";
constexpr char wifiPassword[] = "LILY-240";
WebServer web(80);
bool lastBootReading = false;
bool stableBoot = false;
uint32_t bootChangedAt = 0;
#endif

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
bool bootPressed() {
#ifdef ESP32_PREVIEW
  return preview::bootPresses.exchange(0, std::memory_order_relaxed) % 2 != 0;
#else
  const uint32_t now = millis();
  const bool pressed = digitalRead(bootPin) == LOW;
  if (pressed != lastBootReading) {
    lastBootReading = pressed;
    bootChangedAt = now;
  }
  if (pressed == stableBoot || now - bootChangedAt < debounceMs) {
    return false;
  }
  stableBoot = pressed;
  return stableBoot;
#endif
}

bool startWifi() {
#ifdef ESP32_PREVIEW
  return preview::http::start();
#else
  if (!WiFi.softAP(wifiName, wifiPassword)) {
    WiFi.mode(WIFI_OFF);
    return false;
  }
  web.begin();
  return true;
#endif
}

void showWifiInstructions() {
  using namespace lily_menu;
#ifdef ESP32_PREVIEW
  preview::beginFrame();
#endif
  screen.fillScreen(background);
  text(screen, 17, mode == Mode::Wifi ? "WI-FI" : "WI-FI ERROR", accent, 2);
  screen.fillRect(margin, 42, size - margin * 2, 1, muted);

  if (mode == Mode::WifiError) {
#ifdef ESP32_PREVIEW
    text(screen, 64, "CHECK PORT 8080", primary);
#else
    text(screen, 64, "COULD NOT START WI-FI", primary);
#endif
  } else {
#ifdef ESP32_PREVIEW
    text(screen, 63, "1  OPEN SAFARI ON MAC", muted);
    char url[32];
    std::snprintf(url, sizeof(url), "http://localhost:%d", preview::http::port);
    text(screen, 82, url, primary);
    const char *ip = preview::http::lanAddress();
    if (ip[0]) {
      text(screen, 120, "2  PHONE ON SAME WI-FI", muted);
      std::snprintf(url, sizeof(url), "http://%s:%d", ip, preview::http::port);
      text(screen, 139, url, primary);
    }
#else
    text(screen, 63, "1  JOIN WI-FI ON PHONE", muted);
    text(screen, 82, wifiName, primary, 2);
    text(screen, 108, "PASSWORD", muted);
    text(screen, 125, wifiPassword, primary, 2);
    text(screen, 161, "2  OPEN SAFARI", muted);
    const auto ip = WiFi.softAPIP().toString();
    char url[32];
    std::snprintf(url, sizeof(url), "http://%s", ip.c_str());
    text(screen, 178, url, primary);
#endif
  }

#ifdef ESP32_PREVIEW
  text(screen, 215, "B: BACK TO FLOWER", muted);
  preview::endFrame();
#else
  text(screen, 215, "BOOT: BACK TO FLOWER", muted);
#endif
}

void startFlower() {
  screen.fillScreen(ST77XX_BLACK);
  std::memset(previousCells, 0, sizeof(previousCells));
  shown = -1;
  started = millis();
  mode = Mode::Flower;
}

void toggleMode() {
  if (mode == Mode::Flower) {
    mode = startWifi() ? Mode::Wifi : Mode::WifiError;
    showWifiInstructions();
    return;
  }
#ifdef ESP32_PREVIEW
  preview::http::stop();
#else
  web.stop();
  WiFi.mode(WIFI_OFF);
#endif
  startFlower();
}

void updateFlower() {
  const uint32_t elapsed = static_cast<uint32_t>(millis()) - started;
  if (elapsed >= flowerPeriodMs) {
    started += elapsed / flowerPeriodMs * flowerPeriodMs;
  }
  const uint32_t time = elapsed % flowerPeriodMs;
  const int frame = time < animationMs ? time * lily_frames::fps / 1000
                                       : lily_frames::count - 1;
  if (frame != shown) {
    renderFrame(frame);
    shown = frame;
  }
}
}  // namespace

void setup() {
  screen.init(screenSize, screenSize, SPI_MODE3);
  screen.setSPISpeed(10000000);
#ifndef ESP32_PREVIEW
  pinMode(bootPin, INPUT_PULLUP);
  WiFi.mode(WIFI_OFF);
  web.on("/", HTTP_GET, [] {
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "text/plain; charset=utf-8", "hello world");
  });
#endif
  startFlower();
}

void loop() {
  if (bootPressed()) {
    toggleMode();
  }
  if (mode == Mode::Flower) {
    updateFlower();
  } else if (mode == Mode::Wifi) {
#ifdef ESP32_PREVIEW
    preview::http::poll();
#else
    web.handleClient();
#endif
  }
#ifndef ESP32_PREVIEW
  delay(1);
#endif
}
