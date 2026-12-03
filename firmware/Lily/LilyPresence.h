#pragma once

#include <cstdint>

namespace lily_presence {
constexpr int capacity = 4;
constexpr uint32_t timeoutMs = 5000;

class Devices {
 public:
  void heartbeat(uint32_t address, uint32_t now) {
    if (address == 0) {
      return;
    }
    Device *freeSlot = nullptr;
    for (auto &device : devices) {
      if (!device.active(now)) {
        if (!freeSlot) {
          freeSlot = &device;
        }
      } else if (device.address == address) {
        device.lastSeen = now;
        return;
      }
    }
    if (freeSlot) {
      *freeSlot = {address, now};
    }
  }

  int count(uint32_t now) const {
    int active = 0;
    for (const auto &device : devices) {
      active += device.active(now);
    }
    return active;
  }

 private:
  struct Device {
    uint32_t address = 0;
    uint32_t lastSeen = 0;

    bool active(uint32_t now) const {
      return address != 0 && now - lastSeen < timeoutMs;
    }
  };

  Device devices[capacity]{};
};
}  // namespace lily_presence
