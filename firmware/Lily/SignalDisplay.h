#pragma once

#include "LilyMenu.h"
#include "SignalGame.h"

#include <cstdio>

namespace signal_game {
constexpr uint16_t fieldColor = lily_menu::background;
constexpr uint16_t railColor = 0x318B;
constexpr uint16_t mint = 0x7FF3;
constexpr uint16_t pink = 0xFC9C;
constexpr uint16_t gold = 0xFEC9;
constexpr uint16_t hazardColor = 0xFA49;

class GameDisplay {
 public:
  void invalidate() {
    visible = false;
  }

  template <typename Display>
  void update(Display &screen, const Game &game, uint32_t now) {
    if (visible && game.revision == revision) {
      return;
    }
    const bool redraw = !visible || game.round != round;
#ifdef ESP32_PREVIEW
    preview::beginFrame();
#endif
    if (redraw) {
      screen.fillScreen(fieldColor);
      lily_menu::text(screen, 10, "SIGNAL SHIFT", mint, 2);
      screen.fillRect(10, 52, 220, 1, railColor);
      screen.fillRect(10, 207, 220, 1, railColor);
      if (game.duet()) {
        screen.fillRect(119, 53, 2, 154, railColor);
      }
      lily_menu::text(screen, 219, "CATCH SIGNALS  AVOID MINES", lily_menu::muted);
      lastSeconds = -1;
      lastScore[0] = lastScore[1] = -1;
    } else {
      eraseSprites(screen);
    }

    drawHud(screen, game, now);
    if (game.finished) {
      screen.fillRect(16, 97, 208, 58, fieldColor);
      screen.fillRect(16, 97, 208, 1, railColor);
      screen.fillRect(16, 154, 208, 1, railColor);
      lily_menu::text(screen, 107, "ROUND OVER", gold, 2, 60);
      if (game.duet()) {
        const int first = game.player[0].score;
        const int second = game.player[1].score;
        const char *result = first == second ? "DRAW" : (first > second ? "P1 WINS" : "P2 WINS");
        lily_menu::text(screen, 135, result, lily_menu::primary, 1, 99);
      } else {
        lily_menu::text(screen, 135, "NEW ROUND ON PHONE", lily_menu::primary, 1, 66);
      }
    } else {
      drawSprites(screen, game);
    }
#ifdef ESP32_PREVIEW
    preview::endFrame();
#endif
    visible = true;
    round = game.round;
    revision = game.revision;
  }

 private:
  bool visible = false;
  uint32_t round = 0;
  uint32_t revision = 0;
  int lastSeconds = -1;
  int lastScore[2] = {-1, -1};
  Drop lastDrops[Game::dropCount]{};
  int lastPlayer[2]{};

  template <typename Display>
  void eraseSprites(Display &screen) {
    for (const auto &drop : lastDrops) {
      if (drop.active) {
        screen.fillRect(drop.x - 4, drop.y - 3, 9, 7, fieldColor);
      }
    }
    for (int x : lastPlayer) {
      if (x != 0) {
        screen.fillRect(x - 9, floorY, 19, 7, fieldColor);
      }
    }
  }

  template <typename Display>
  void drawSprites(Display &screen, const Game &game) {
    for (int i = 0; i < Game::dropCount; ++i) {
      const auto &drop = game.drops[i];
      lastDrops[i] = drop;
      if (!drop.active) {
        continue;
      }
      const uint16_t color = drop.hazard ? hazardColor : gold;
      screen.fillRect(drop.x - 3, drop.y - 1, 7, 3, color);
      screen.fillRect(drop.x - 1, drop.y - 3, 3, 7, color);
      if (drop.hazard) {
        screen.drawPixel(drop.x, drop.y, fieldColor);
      }
    }
    for (int i = 0; i < 2; ++i) {
      lastPlayer[i] = game.player[i].token ? game.player[i].x : 0;
      const int x = lastPlayer[i];
      if (x != 0) {
        const uint16_t color = i == 0 ? mint : pink;
        screen.fillRect(x - 9, floorY + 3, 19, 4, color);
        screen.fillRect(x - 3, floorY, 7, 3, color);
        screen.fillRect(x - 7, floorY + 5, 15, 2, lily_menu::primary);
      }
    }
  }

  template <typename Display>
  void drawHud(Display &screen, const Game &game, uint32_t now) {
    for (int i = 0; i < 2; ++i) {
      if (game.player[i].token && lastScore[i] != game.player[i].score) {
        lastScore[i] = game.player[i].score;
        char score[16];
        std::snprintf(score, sizeof(score), "P%d %02d", i + 1, lastScore[i]);
        lily_menu::text(screen, 35, score, i == 0 ? mint : pink, 1, i == 0 ? 14 : 194);
      }
    }
    const int seconds = game.secondsLeft(now);
    if (seconds != lastSeconds) {
      lastSeconds = seconds;
      char time[16];
      std::snprintf(time, sizeof(time), "00:%02d", seconds);
      lily_menu::text(screen, 35, time, gold, 1, 105);
    }
  }
};
}  // namespace signal_game
