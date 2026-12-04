#pragma once

#include <cstdint>

namespace lily_state {
enum class Mode { Flower, ConnectionInfo, WifiError, Game };
enum class Event { BootPressed, WifiFailed, PaletteSelected, TimedOut, GameJoined, GameClosed };

constexpr Mode nextMode(Mode mode, Event event, bool wifiReady, bool gameActive) {
  switch (event) {
    case Event::BootPressed:
      if (mode == Mode::Flower || mode == Mode::Game) {
        return wifiReady ? Mode::ConnectionInfo : Mode::WifiError;
      }
      return gameActive ? Mode::Game : Mode::Flower;
    case Event::WifiFailed:
      return Mode::WifiError;
    case Event::PaletteSelected:
      return gameActive ? mode : Mode::Flower;
    case Event::TimedOut:
      return gameActive ? Mode::Game : Mode::Flower;
    case Event::GameJoined:
      return Mode::Game;
    case Event::GameClosed:
      return mode == Mode::Game ? Mode::Flower : mode;
  }
  return mode;
}

constexpr uint32_t connectionInfoMs = 120000;
constexpr uint32_t wifiErrorMs = 3000;
constexpr uint32_t wifiRetryMs = 5000;

constexpr bool timedOut(Mode mode, uint32_t enteredAt, uint32_t now) {
  switch (mode) {
    case Mode::ConnectionInfo: return now - enteredAt >= connectionInfoMs;
    case Mode::WifiError: return now - enteredAt >= wifiErrorMs;
    case Mode::Flower:
    case Mode::Game: return false;
  }
  return false;
}
}  // namespace lily_state
