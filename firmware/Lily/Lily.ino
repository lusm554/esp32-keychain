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
#include "LilyPresence.h"
#include "LilyState.h"
#include "LilyWeb.h"
#include "SignalDisplay.h"

#include <cstdio>
#include <cstring>
#include <string_view>

namespace {
using lily_state::Event;
using lily_state::Mode;

Mode mode = Mode::Flower;
uint32_t modeEnteredAt = 0;
uint32_t wifiAttemptedAt = 0;
bool wifiReady = false;
int palette = 0;
lily_presence::Devices devices;
int shownDevices = 0;

Adafruit_ST7789 screen(-1, D0, D1);
lily_animation::Player animation(screen);
signal_game::Game game;
signal_game::GameDisplay gameDisplay;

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
  const bool showPalette = palette != choice || mode != Mode::Flower;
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
  if (showPalette && !game.active()) {
    dispatch(Event::PaletteSelected);
    animation.showPalette();
  }
  return true;
}

const char *activePalette() {
  static constexpr const char *colors[] = {"0", "1", "2"};
  static_assert(sizeof(colors) / sizeof(colors[0]) == lily_web::paletteCount);
  return colors[palette];
}

struct WebReply {
  int status;
  const char *body;
  const char *contentType = "text/plain; charset=utf-8";
};

WebReply handleRequest(std::string_view method, std::string_view target, uint32_t clientAddress) {
  if (method == "GET" && target == "/") {
    return {200, palettePage(), "text/html; charset=utf-8"};
  }
  if (method == "POST") {
    if (target == lily_web::presencePath) {
      devices.heartbeat(clientAddress, millis());
      return {200, activePalette()};
    }
    for (int i = 0; i < lily_web::paletteCount; ++i) {
      if (target == lily_web::paths[i]) {
        return selectPalette(i) ? WebReply{200, lily_web::saved, "text/html; charset=utf-8"}
                                : WebReply{500, lily_web::saveFailed};
      }
    }

    signal_game::Command command{};
    if (signal_game::parse(target, command)) {
      const auto now = static_cast<uint32_t>(millis());
      game.update(now);
      const int status = game.control(command, now);
      if (status == 409) {
        return {409, "Controller unavailable"};
      }
      if (status == 200) {
        if (command.action == "join") {
          dispatch(Event::GameJoined);
        } else if (!game.active()) {
          dispatch(Event::GameClosed);
        }
        devices.heartbeat(clientAddress, now);
        return {200, game.finished ? "finished" : "playing"};
      }
    }
  }
  return {404, "Not found"};
}

#ifdef ESP32_PREVIEW
preview::http::Response route(std::string_view method, std::string_view target, uint32_t address) {
  const auto reply = handleRequest(method, target, address);
  return {reply.status, reply.body, reply.contentType};
}
#endif

bool startWifi() {
#ifdef ESP32_PREVIEW
  return preview::http::start(route);
#else
  if (!WiFi.softAP(wifiName, wifiPassword, 1, false, lily_presence::capacity)) {
    WiFi.mode(WIFI_OFF);
    return false;
  }
  web.begin();
  return true;
#endif
}

constexpr int badgeTop = 191;
constexpr uint16_t badgeBackground = 0x1907;

void drawDeviceCount(int count) {
  static_assert(lily_presence::capacity <= 9);
  char digit[] = {static_cast<char>('0' + count), '\0'};
  lily_menu::text(screen, badgeTop + 3, digit,
                  count ? lily_menu::accent : lily_menu::muted, 2, 204, badgeBackground);
}

void showWifiInstructions() {
  using namespace lily_menu;
#ifdef ESP32_PREVIEW
  preview::beginFrame();
#endif
  screen.fillScreen(background);
  text(screen, 17, mode == Mode::ConnectionInfo ? "WI-FI" : "WI-FI ERROR", accent, 2);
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
#ifdef ESP32_BROWSER_PREVIEW
    text(screen, 63, "1  OPEN MENU ON PC", muted);
#else
    text(screen, 63, "1  OPEN SAFARI ON MAC", muted);
#endif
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
    screen.fillRect(margin, badgeTop, size - margin * 2, 20, badgeBackground);
    screen.fillRect(margin, badgeTop, 2, 20, accent);
    text(screen, badgeTop + 7, "DEVICES ONLINE", primary, 1, margin + 10, badgeBackground);
    drawDeviceCount(shownDevices);
  }

#ifdef ESP32_PREVIEW
  text(screen, 221, "B: BACK TO FLOWER", muted);
  preview::endFrame();
#else
  text(screen, 221, "BOOT: BACK TO FLOWER", muted);
#endif
}

void tryWifi() {
  wifiReady = startWifi();
  wifiAttemptedAt = millis();
}

void dispatch(Event event) {
  const Mode next = lily_state::nextMode(mode, event, wifiReady, game.active());
  if (next == mode) {
    return;
  }
  mode = next;
  switch (mode) {
    case Mode::Flower:
      animation.restart();
      break;
    case Mode::ConnectionInfo:
      shownDevices = devices.count(millis());
      showWifiInstructions();
      break;
    case Mode::WifiError:
      showWifiInstructions();
      break;
    case Mode::Game:
      gameDisplay.invalidate();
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
  web.onNotFound([] {
    const char *method = web.method() == HTTP_GET ? "GET" : (web.method() == HTTP_POST ? "POST" : "");
    const auto path = web.uri();
    const auto reply = handleRequest(method, path.c_str(), static_cast<uint32_t>(web.client().remoteIP()));
    web.sendHeader("Cache-Control", "no-store");
    web.send(reply.status, reply.contentType, reply.body);
  });
#endif
  if (palette < 0 || palette >= lily_web::paletteCount) {
    palette = 0;
  }
  tryWifi();
  if (wifiReady) {
    animation.restart();
  } else {
    dispatch(Event::WifiFailed);
  }
}

void loop() {
  if (bootPressed()) {
    dispatch(Event::BootPressed);
  }

  if (!wifiReady && static_cast<uint32_t>(millis()) - wifiAttemptedAt >= lily_state::wifiRetryMs) {
    tryWifi();
  }
  if (wifiReady) {
    serveHttp();
  }

  const uint32_t now = millis();
  game.update(now);
  if (mode == Mode::Game && !game.active()) {
    dispatch(Event::GameClosed);
  }
  if (mode == Mode::Game) {
    gameDisplay.update(screen, game, now);
  } else if (mode == Mode::Flower) {
    animation.update(palette);
  } else if (mode == Mode::ConnectionInfo) {
    const int online = devices.count(now);
    if (online != shownDevices) {
      drawDeviceCount(online);
      shownDevices = online;
    }
  }
  if (lily_state::timedOut(mode, modeEnteredAt, now)) {
    dispatch(Event::TimedOut);
  }
#ifndef ESP32_PREVIEW
  delay(1);
#endif
}
