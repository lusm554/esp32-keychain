#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace signal_game {
constexpr int floorY = 194;
constexpr uint32_t roundMs = 30000;
constexpr uint32_t controllerTimeoutMs = 5000;
constexpr uint32_t movementTimeoutMs = 650;

struct Controller {
  uint32_t token = 0;
  uint32_t seenAt = 0;
  uint32_t inputAt = 0;
  int direction = 0;
  int x = 120;
  int score = 0;
};

struct Drop {
  int x = 0;
  int y = 0;
  bool active = false;
  bool hazard = false;
};

struct Command {
  int slot;
  uint32_t token;
  std::string_view action;
};

inline bool parse(std::string_view path, Command &command) {
  // /game/1/0123abcd/left
  if (path.size() < 18 || path.substr(0, 6) != "/game/" ||
      (path[6] != '1' && path[6] != '2') || path[7] != '/' || path[16] != '/') {
    return false;
  }
  uint32_t token = 0;
  for (const char digit : path.substr(8, 8)) {
    if (digit >= '0' && digit <= '9') {
      token = token * 16 + (digit - '0');
    } else if (digit >= 'a' && digit <= 'f') {
      token = token * 16 + (digit - 'a' + 10);
    } else {
      return false;
    }
  }
  command = {path[6] - '1', token, path.substr(17)};
  return token != 0;
}

class Game {
 public:
  static constexpr int dropCount = 8;
  Controller player[2];
  Drop drops[dropCount];
  uint32_t round = 0;
  uint32_t revision = 0;
  bool finished = false;

  bool active() const {
    return player[0].token || player[1].token;
  }

  bool duet() const {
    return player[0].token && player[1].token;
  }

  int secondsLeft(uint32_t now) const {
    const uint32_t elapsed = now - startedAt;
    return elapsed >= roundMs ? 0 : (roundMs - elapsed + 999) / 1000;
  }

  int control(const Command &command, uint32_t now) {
    auto &slot = player[command.slot];
    const auto action = command.action;
    if (action == "join") {
      if (slot.token && slot.token != command.token) {
        return 409;
      }
      if (!slot.token) {
        slot = {command.token, now, now};
        restart(now);
      }
    } else if (action != "left" && action != "right" && action != "idle" &&
               action != "again" && action != "leave") {
      return 404;
    } else if (slot.token != command.token) {
      return 409;
    } else if (action == "leave") {
      slot = {};
      if (active()) {
        restart(now);
      }
      return 200;
    } else if (action == "again") {
      if (finished) {
        restart(now);
      }
    } else {
      slot.direction = action == "left" ? -1 : (action == "right" ? 1 : 0);
      slot.inputAt = now;
    }
    slot.seenAt = now;
    return 200;
  }

  void update(uint32_t now) {
    bool left = false;
    for (auto &slot : player) {
      if (slot.token && now - slot.seenAt >= controllerTimeoutMs) {
        slot = {};
        left = true;
      }
    }
    if (!active()) {
      return;
    }
    if (left) {
      restart(now);
    }
    if (finished) {
      return;
    }
    const uint32_t elapsed = now - startedAt;
    if (elapsed >= roundMs) {
      finished = true;
      ++revision;
      return;
    }

    constexpr uint32_t stepMs = 33;
    const auto steps = std::min<uint32_t>((now - steppedAt) / stepMs, 3);
    if (!steps) {
      return;
    }
    steppedAt = now - (now - steppedAt) % stepMs;
    for (unsigned i = 0; i < steps; ++i) {
      step(now, elapsed);
    }
    if (now - spawnAt >= 680) {
      spawnAt = now;
      spawn();
    }
    ++revision;
  }

 private:
  uint32_t startedAt = 0;
  uint32_t steppedAt = 0;
  uint32_t spawnAt = 0;
  uint32_t random = 0x3271ff1u;
  unsigned waves = 0;

  void restart(uint32_t now) {
    startedAt = steppedAt = now;
    spawnAt = now - 460;
    waves = 0;
    finished = false;
    ++round;
    ++revision;
    for (int i = 0; i < 2; ++i) {
      player[i].x = duet() ? 60 + i * 120 : 120;
      player[i].score = 0;
      player[i].direction = 0;
    }
    for (auto &drop : drops) {
      drop = {};
    }
  }

  void addDrop(int x, bool hazard) {
    for (auto &drop : drops) {
      if (!drop.active) {
        drop = {x, 57, true, hazard};
        return;
      }
    }
  }

  void spawn() {
    random = random * 1664525u + 1013904223u;
    const bool hazard = ++waves % 4 == 0;
    if (duet()) {
      const int x = 20 + (random >> 8) % 80;
      addDrop(x, hazard);
      addDrop(240 - x, hazard);
    } else {
      addDrop(24 + (random >> 8) % 192, hazard);
    }
  }

  void step(uint32_t now, uint32_t elapsed) {
    const bool two = duet();
    for (int i = 0; i < 2; ++i) {
      auto &slot = player[i];
      if (slot.token && now - slot.inputAt < movementTimeoutMs) {
        const int low = two && i == 1 ? 132 : 21;
        const int high = two && i == 0 ? 108 : 219;
        slot.x = std::clamp(slot.x + slot.direction * 5, low, high);
      }
    }
    for (auto &drop : drops) {
      if (!drop.active) {
        continue;
      }
      drop.y += 4 + elapsed / 10000;
      if (drop.y < floorY - 5) {
        continue;
      }
      const auto i = two ? static_cast<int>(drop.x >= 120) : static_cast<int>(!player[0].token);
      auto &collector = player[i];
      if (drop.x >= collector.x - 12 && drop.x <= collector.x + 12 && drop.y <= floorY + 5) {
        collector.score = drop.hazard ? std::max(0, collector.score - 1) : collector.score + 1;
        drop.active = false;
      } else if (drop.y > 201) {
        drop.active = false;
      }
    }
  }
};
}  // namespace signal_game
