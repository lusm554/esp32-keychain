#include "../../firmware/Lily/Lily.ino"

#include <algorithm>
#include <cassert>
#include <cstdio>

namespace {
int savedPalette = 2;
bool failSave = false;
bool failStart = true;
bool listening = false;
unsigned saveCount = 0;
unsigned startCount = 0;
preview::http::Handler handler = nullptr;

void pressBoot() {
  preview::bootPresses.fetch_add(1, std::memory_order_relaxed);
  loop();
}

void elapse(uint32_t timeoutMs) {
  modeEnteredAt = static_cast<uint32_t>(millis()) - timeoutMs;
  loop();
}

void expectFlower(int color, bool network = true) {
  assert(mode == Mode::Flower);
  assert(listening == network && palette == color && savedPalette == color);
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
  ++startCount;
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
  static_assert(!timedOut(Mode::Flower, nearWrap, nearWrap + connectionInfoMs));
  static_assert(!timedOut(Mode::ConnectionInfo, nearWrap, nearWrap + connectionInfoMs - 1));
  static_assert(timedOut(Mode::ConnectionInfo, nearWrap, nearWrap + connectionInfoMs));

  setup();
  assert(mode == Mode::WifiError && !wifiReady && startCount == 1);
  elapse(wifiErrorMs);
  expectFlower(2, false);
  pressBoot();
  assert(mode == Mode::WifiError);
  pressBoot();
  expectFlower(2, false);

  failStart = false;
  wifiAttemptedAt = static_cast<uint32_t>(millis()) - wifiRetryMs;
  loop();
  expectFlower(2);
  assert(wifiReady && startCount == 2);
  const auto page = handler("GET", "/", 1);
  assert(page.status == 200);
  assert(std::strstr(page.body, "<main data-current=\"2\"") != nullptr);
  assert(handler("POST", "/palette/9", 1).status == 404);
  assert(handler("GET", "/palette/1", 1).status == 404);

  assert(std::strcmp(handler("POST", "/presence", 1).body, "2") == 0);
  pressBoot();
  assert(mode == Mode::ConnectionInfo && listening && shownDevices == 1);
  const auto instructions = preview::framebuffer;
  assert(handler("POST", "/presence", 1).status == 200);
  assert(handler("POST", "/presence", 2).status == 200);
  loop();
  assert(shownDevices == 2 && preview::framebuffer != instructions);
  pressBoot();
  expectFlower(2);
  pressBoot();
  assert(shownDevices == 2 && listening);
  elapse(connectionInfoMs);
  expectFlower(2);
  assert(saveCount == 0 && startCount == 2);

  pressBoot();
  devices = {};
  const uint32_t now = millis();
  devices.heartbeat(1, now - lily_presence::timeoutMs);
  devices.heartbeat(2, now - lily_presence::timeoutMs + 100);
  loop();
  assert(shownDevices == 1);
  devices.heartbeat(2, now - lily_presence::timeoutMs);
  loop();
  assert(shownDevices == 0 && listening);
  pressBoot();
  expectFlower(2);

  failSave = true;
  assert(handler("POST", "/palette/1", 1).status == 500);
  expectFlower(2);
  failSave = false;
  assert(handler("POST", "/palette/1", 1).status == 200);
  loop();
  expectFlower(1);
  const auto lavender = preview::framebuffer;
  assert(std::any_of(lavender.begin(), lavender.end(), [](auto pixel) { return pixel != 0; }));
  assert(handler("POST", "/palette/0", 1).status == 200);
  loop();
  expectFlower(0);
  assert(preview::framebuffer != lavender);
  assert(std::strcmp(handler("POST", "/presence", 1).body, "0") == 0);

  pressBoot();
  assert(mode == Mode::ConnectionInfo);
  assert(handler("POST", "/palette/0", 1).status == 200);
  loop();
  expectFlower(0);
  assert(saveCount == 3 && startCount == 2);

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

  std::puts("Lily preview: permanent Wi-Fi, display toggle, retry, live palettes and presence passed.");
}
