#pragma once

#if defined(LILY_PROFILE) && LILY_PROFILE && !defined(ESP32_PREVIEW)
#include <Arduino.h>

#include "LilyFrames.h"

namespace lily_timing {
namespace detail {
constexpr unsigned reportFrames = 120;
constexpr uint32_t budgetUs = 1000000u / lily_frames::fps;

struct Stats {
  uint32_t cpuPeak = 0;
  uint32_t spiPeak = 0;
  uint32_t framePeak = 0;
  unsigned frames = 0;
  unsigned overBudget = 0;
  unsigned skipped = 0;
  int slowestFrame = 0;
  int slowestSpiFrame = 0;
};

inline Stats stats;

inline void keepPeak(uint32_t &peak, uint32_t sample) {
  if (sample > peak) {
    peak = sample;
  }
}
}  // namespace detail

inline void begin() {
  Serial.begin(115200);
}

class Frame {
public:
  void beginSpi() {
    spiStartedAt = micros();
  }

  void endSpi() {
    spiUs += static_cast<uint32_t>(micros()) - spiStartedAt;
  }

  void finish(int frame, int skipped) const {
    // Includes non-SPI work such as decoding, change detection and rasterization.
    const uint32_t frameUs = static_cast<uint32_t>(micros()) - startedAt;
    auto &stats = detail::stats;
    detail::keepPeak(stats.cpuPeak, frameUs - spiUs);
    if (spiUs > stats.spiPeak) {
      stats.spiPeak = spiUs;
      stats.slowestSpiFrame = frame;
    }
    if (frameUs > stats.framePeak) {
      stats.framePeak = frameUs;
      stats.slowestFrame = frame;
    }
    stats.skipped += skipped;
    stats.overBudget += frameUs > detail::budgetUs;
    if (++stats.frames == detail::reportFrames) {
      Serial.printf("Lily timing: frames=%u cpu_peak_us=%lu spi_peak_us=%lu frame_peak_us=%lu "
                    "slowest_frame=%d slowest_spi_frame=%d over_budget=%u skipped=%u budget_us=%lu\n",
                    stats.frames, static_cast<unsigned long>(stats.cpuPeak),
                    static_cast<unsigned long>(stats.spiPeak),
                    static_cast<unsigned long>(stats.framePeak), stats.slowestFrame,
                    stats.slowestSpiFrame, stats.overBudget, stats.skipped,
                    static_cast<unsigned long>(detail::budgetUs));
      stats = {};
    }
  }

private:
  uint32_t startedAt = micros();
  uint32_t spiStartedAt = 0;
  uint32_t spiUs = 0;
};
}  // namespace lily_timing
#else
namespace lily_timing {
inline void begin() {}

class Frame {
public:
  void beginSpi() {}
  void endSpi() {}
  void finish(int, int) const {}
};
}  // namespace lily_timing
#endif
