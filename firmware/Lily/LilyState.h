#pragma once

#include <cstdint>

namespace lily_state {
enum class Mode { Flower, StartingWifi, Wifi, Confirming, WifiError };
enum class Event { BootPressed, WifiStarted, WifiFailed, PaletteSaved, TimedOut };

constexpr Mode nextMode(Mode mode, Event event) {
  switch (mode) {
    case Mode::Flower:
      return event == Event::BootPressed ? Mode::StartingWifi : mode;
    case Mode::StartingWifi:
      if (event == Event::WifiStarted) {
        return Mode::Wifi;
      }
      if (event == Event::WifiFailed) {
        return Mode::WifiError;
      }
      return mode;
    case Mode::Wifi:
      if (event == Event::PaletteSaved) {
        return Mode::Confirming;
      }
      [[fallthrough]];
    case Mode::Confirming:
    case Mode::WifiError:
      return event == Event::BootPressed || event == Event::TimedOut ? Mode::Flower : mode;
  }
  return mode;
}

constexpr uint32_t wifiTimeoutMs = 120000;
constexpr uint32_t confirmationMs = 700;
constexpr uint32_t wifiErrorMs = 3000;

constexpr uint32_t timeout(Mode mode) {
  switch (mode) {
    case Mode::Wifi: return wifiTimeoutMs;
    case Mode::Confirming: return confirmationMs;
    case Mode::WifiError: return wifiErrorMs;
    default: return 0;
  }
}

constexpr bool timedOut(Mode mode, uint32_t enteredAt, uint32_t now) {
  const uint32_t interval = timeout(mode);
  return interval != 0 && now - enteredAt >= interval;
}
}  // namespace lily_state
