#ifdef ESP32_PREVIEW
#include "ArduinoPreview.h"
#include "PreviewHttp.h"
#include "PreviewPreferences.h"
#else
#include <Adafruit_ST7789.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#endif

#include "LilyAnimation.h"
#include "LilyMenu.h"
#include "LilyState.h"
#include "LilyWeb.h"

#include <cstdio>
#include <cstring>

namespace {
using lily_state::Event;
using lily_state::Mode;

Mode mode = Mode::Flower;
uint32_t modeEnteredAt = 0;
int palette = 0;

Adafruit_ST7789 screen(-1, D0, D1);
lily_animation::Player animation(screen);

void dispatch(Event event);

#ifndef ESP32_PREVIEW
constexpr int bootPin = 0;
constexpr uint32_t debounceMs = 35;
constexpr char wifiName[] = "FLOWER-KEYCHAIN";
constexpr char wifiPassword[] = "LILY-240";
WebServer web(80);
Preferences preferences;
bool preferencesOpen;
bool lastBootReading = false;
bool stableBoot = false;
uint32_t bootChangedAt = 0;
#endif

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

const char *palettePage() {
  constexpr char attribute[] = "<main data-current=\"";
  if (auto *current = std::strstr(lily_web::page, attribute)) {
    current[sizeof(attribute) - 1] = '0' + palette;
  }
  return lily_web::page;
}

bool selectPalette(int choice) {
  if (mode == Mode::Confirming) {
    return choice == palette;
  }
  if (mode != Mode::Wifi) {
    return false;
  }
  if (choice != palette) {
#ifdef ESP32_PREVIEW
    if (!preview::savePalette(choice)) {
#else
    if (!preferencesOpen || preferences.putUChar("palette", choice) != 1) {
#endif
      return false;
    }
  }
  palette = choice;
  dispatch(Event::PaletteSaved);
  return true;
}

#ifdef ESP32_PREVIEW
preview::http::Response route(std::string_view method, std::string_view target) {
  if (method == "GET" && target == "/") {
    return {200, palettePage()};
  }
  if (method == "POST") {
    for (int i = 0; i < lily_web::paletteCount; ++i) {
      if (target == lily_web::paths[i]) {
        return selectPalette(i) ? preview::http::Response{200, lily_web::saved}
                                : preview::http::Response{500, lily_web::saveFailed};
      }
    }
  }
  return {404, "Not found"};
}
#endif

bool startWifi() {
#ifdef ESP32_PREVIEW
  return preview::http::start(route);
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
    text(screen, 64, "PORT 8080 UNAVAILABLE", primary);
#else
    text(screen, 64, "COULD NOT START WI-FI", primary);
#endif
    text(screen, 86, "RETURNING TO FLOWER", muted);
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

void stopWifi() {
#ifdef ESP32_PREVIEW
  preview::http::stop();
#else
  web.stop();
  WiFi.mode(WIFI_OFF);
#endif
}

void dispatch(Event event) {
  const Mode next = lily_state::nextMode(mode, event);
  if (next == mode) {
    return;
  }
  mode = next;
  switch (mode) {
    case Mode::Flower:
      stopWifi();
      animation.restart();
      break;
    case Mode::Wifi:
    case Mode::WifiError:
      showWifiInstructions();
      break;
    case Mode::StartingWifi:
    case Mode::Confirming:
      break;
  }
  modeEnteredAt = millis();
}

void serveHttp() {
#ifdef ESP32_PREVIEW
  preview::http::poll();
#else
  web.handleClient();
#endif
}
}  // namespace

void setup() {
  screen.init(lily_animation::screenSize, lily_animation::screenSize, SPI_MODE3);
  screen.setSPISpeed(10000000);
  lily_timing::begin();
#ifdef ESP32_PREVIEW
  palette = preview::loadPalette();
#else
  pinMode(bootPin, INPUT_PULLUP);
  WiFi.mode(WIFI_OFF);
  preferencesOpen = preferences.begin("lily", false);
  palette = preferencesOpen ? preferences.getUChar("palette", 0) : 0;
  web.on("/", HTTP_GET, [] {
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "text/html; charset=utf-8", palettePage());
  });
  for (int i = 0; i < lily_web::paletteCount; ++i) {
    web.on(lily_web::paths[i], HTTP_POST, [i] {
      const bool saved = selectPalette(i);
      web.sendHeader("Cache-Control", "no-store");
      if (saved) {
        web.send(200, "text/html; charset=utf-8", lily_web::saved);
      } else {
        web.send(500, "text/plain; charset=utf-8", lily_web::saveFailed);
      }
    });
  }
#endif
  if (palette < 0 || palette >= lily_web::paletteCount) {
    palette = 0;
  }
  animation.restart();
}

void loop() {
  if (bootPressed()) {
    dispatch(Event::BootPressed);
  }

  switch (mode) {
    case Mode::Flower:
      animation.update(palette);
      break;
    case Mode::StartingWifi:
      dispatch(startWifi() ? Event::WifiStarted : Event::WifiFailed);
      break;
    case Mode::Wifi:
    case Mode::Confirming:
      serveHttp();
      break;
    case Mode::WifiError:
      break;
  }
  if (lily_state::timedOut(mode, modeEnteredAt, millis())) {
    dispatch(Event::TimedOut);
  }
#ifndef ESP32_PREVIEW
  delay(1);
#endif
}
