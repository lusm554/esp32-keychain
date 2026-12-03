#include "../../firmware/Lily/Lily.ino"

#include <cassert>
#include <cstdio>

namespace {
int savedPalette = 2;
bool failSave = false;
bool failStart = false;
bool listening = false;
unsigned saveCount = 0;
preview::http::Handler handler = nullptr;

void pressBoot() {
  preview::bootPresses.fetch_add(1, std::memory_order_relaxed);
  loop();
}

void elapse(uint32_t timeoutMs) {
  modeEnteredAt = static_cast<uint32_t>(millis()) - timeoutMs;
  loop();
}

void expectFlower(int color) {
  assert(mode == Mode::Flower);
  assert(!listening && palette == color && savedPalette == color);
  assert(preview::framebuffer.front() == ST77XX_BLACK);
  assert(preview::framebuffer.back() == ST77XX_BLACK);
}
}  // namespace

namespace preview {
int loadPalette() {
  return savedPalette;
}

bool savePalette(int value) {
  ++saveCount;
  if (failSave) {
    return false;
  }
  savedPalette = value;
  return true;
}

namespace http {
bool start(Handler routeHandler) {
  handler = routeHandler;
  listening = !failStart;
  return listening;
}

void stop() {
  listening = false;
}

void poll() {
  assert(listening);
}

const char *lanAddress() {
  return "";
}
}  // namespace http
}  // namespace preview

int main() {
  using namespace lily_state;
  constexpr uint32_t nearWrap = UINT32_MAX - 100;
  static_assert(!timedOut(Mode::Flower, nearWrap, nearWrap + wifiTimeoutMs));
  static_assert(!timedOut(Mode::Wifi, nearWrap, nearWrap + wifiTimeoutMs - 1));
  static_assert(timedOut(Mode::Wifi, nearWrap, nearWrap + wifiTimeoutMs));

  setup();
  expectFlower(2);

  pressBoot();
  assert(mode == Mode::Wifi && listening);
  const auto instructions = preview::framebuffer;
  const auto page = handler("GET", "/", 1);
  assert(page.status == 200);
  assert(std::strstr(page.body, "<main data-current=\"2\"") != nullptr);
  assert(handler("POST", "/palette/9", 1).status == 404);
  assert(handler("GET", "/palette/1", 1).status == 404);
  pressBoot();
  expectFlower(2);
  assert(saveCount == 0);

  pressBoot();
  assert(shownDevices == 0);
  assert(handler("POST", "/presence", 1).status == 200);
  loop();
  assert(shownDevices == 1 && preview::framebuffer != instructions);
  assert(handler("POST", "/presence", 1).status == 200);
  assert(handler("POST", "/presence", 2).status == 200);
  loop();
  assert(shownDevices == 2);
  devices = {};
  const uint32_t now = millis();
  devices.heartbeat(1, now - lily_presence::timeoutMs);
  devices.heartbeat(2, now - lily_presence::timeoutMs + 100);
  loop();
  assert(shownDevices == 1);
  devices.heartbeat(2, now - lily_presence::timeoutMs);
  loop();
  assert(shownDevices == 0 && preview::framebuffer == instructions);
  pressBoot();
  expectFlower(2);

  lily_presence::Devices tracked;
  tracked.heartbeat(1, nearWrap);
  tracked.heartbeat(1, nearWrap + 2000);
  tracked.heartbeat(2, nearWrap + 2000);
  assert(tracked.count(nearWrap + 6999) == 2);
  assert(tracked.count(nearWrap + 7000) == 0);
  for (int i = 1; i <= lily_presence::capacity; ++i) {
    tracked.heartbeat(i, 10000);
  }
  tracked.heartbeat(10, 10000);
  assert(tracked.count(10000) == lily_presence::capacity);
  tracked.heartbeat(10, 15000);
  assert(tracked.count(15000) == 1);

  pressBoot();
  elapse(wifiTimeoutMs);
  expectFlower(2);

  failStart = true;
  pressBoot();
  assert(mode == Mode::WifiError && !listening);
  assert(preview::framebuffer != instructions);
  constexpr uint32_t errorStart = UINT32_MAX - 100;
  assert(!timedOut(mode, errorStart, errorStart + wifiErrorMs - 1));
  assert(timedOut(mode, errorStart, errorStart + wifiErrorMs));
  elapse(wifiErrorMs);
  expectFlower(2);

  pressBoot();
  assert(mode == Mode::WifiError);
  pressBoot();
  expectFlower(2);
  failStart = false;

  pressBoot();
  failSave = true;
  assert(handler("POST", "/palette/1", 1).status == 500);
  assert(mode == Mode::Wifi && palette == 2 && listening);
  failSave = false;
  assert(handler("POST", "/palette/1", 1).status == 200);
  assert(mode == Mode::Confirming && listening && savedPalette == 1);
  assert(handler("POST", "/palette/1", 1).status == 200);
  assert(handler("POST", "/palette/0", 1).status == 500);
  assert(saveCount == 2);
  elapse(confirmationMs);
  expectFlower(1);

  pressBoot();
  assert(handler("POST", "/palette/1", 1).status == 200);
  assert(mode == Mode::Confirming && saveCount == 2);
  pressBoot();
  expectFlower(1);

  std::puts("Lily preview: cancellation, timeout, Wi-Fi failure, retry, device presence and palette persistence passed.");
}
