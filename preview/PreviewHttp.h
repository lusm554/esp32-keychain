#pragma once

namespace preview::http {
inline constexpr int port = 8080;

bool start();
void stop();
void poll();
const char *lanAddress();
}  // namespace preview::http
