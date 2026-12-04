#pragma once

#include <cstdint>
#include <string_view>

namespace preview::http {
inline constexpr int port = 8080;

struct Response {
  int status;
  const char *body;
  const char *contentType = "text/plain; charset=utf-8";
};
using Handler = Response (*)(std::string_view method, std::string_view target, uint32_t clientAddress);

bool start(Handler handler);
void stop();
void poll();
const char *lanAddress();
}  // namespace preview::http
