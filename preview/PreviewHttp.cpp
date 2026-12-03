#include "PreviewHttp.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <string_view>

namespace preview::http {
namespace {
using Clock = std::chrono::steady_clock;

int listener = -1;
int client = -1;
Clock::time_point acceptedAt;
char request[8192];
size_t received;
std::string_view response;
char address[INET_ADDRSTRLEN];

constexpr std::string_view greeting =
    "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\n"
    "Content-Length: 11\r\nCache-Control: no-store\r\nConnection: close\r\n\r\nhello world";
constexpr std::string_view notFound =
    "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

void closeSocket(int &socket) {
  if (socket >= 0) {
    close(socket);
    socket = -1;
  }
}

bool canRetry() {
  return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}
}  // namespace

bool start() {
  if (listener >= 0) {
    return true;
  }
  listener = socket(AF_INET, SOCK_STREAM, 0);
  if (listener < 0) {
    return false;
  }

  const int yes = 1;
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(port);
  local.sin_addr.s_addr = htonl(INADDR_ANY);
  if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0 ||
      fcntl(listener, F_SETFL, O_NONBLOCK) < 0 ||
      bind(listener, reinterpret_cast<sockaddr *>(&local), sizeof(local)) < 0 ||
      listen(listener, 4) < 0) {
    closeSocket(listener);
    return false;
  }
  return true;
}

void stop() {
  closeSocket(client);
  closeSocket(listener);
}

void poll() {
  if (listener < 0) {
    return;
  }
  if (client < 0) {
    client = accept(listener, nullptr, nullptr);
    if (client < 0) {
      return;
    }
    const int yes = 1;
    if (fcntl(client, F_SETFL, O_NONBLOCK) < 0 ||
        setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes)) < 0) {
      closeSocket(client);
      return;
    }
    acceptedAt = Clock::now();
    received = 0;
    response = {};
  }
  if (Clock::now() - acceptedAt > std::chrono::seconds(2)) {
    closeSocket(client);
    return;
  }
  if (response.empty()) {
    const auto count = recv(client, request + received, sizeof(request) - received, 0);
    if (count <= 0) {
      if (count == 0 || !canRetry()) {
        closeSocket(client);
      }
      return;
    }
    received += count;
    const std::string_view header(request, received);
    if (header.find("\r\n\r\n") == std::string_view::npos) {
      if (received == sizeof(request)) {
        closeSocket(client);
      }
      return;
    }
    response = header.substr(0, 6) == "GET / " ? greeting : notFound;
  }
  const auto sent = send(client, response.data(), response.size(), 0);
  if (sent > 0) {
    response.remove_prefix(sent);
  }
  if (response.empty() || (sent < 0 && !canRetry())) {
    closeSocket(client);
  }
}

const char *lanAddress() {
  address[0] = '\0';
  ifaddrs *interfaces = nullptr;
  if (getifaddrs(&interfaces) != 0) {
    return address;
  }
  for (auto *iface = interfaces; iface; iface = iface->ifa_next) {
    if (iface->ifa_addr && iface->ifa_addr->sa_family == AF_INET &&
        (iface->ifa_flags & (IFF_UP | IFF_RUNNING | IFF_BROADCAST)) ==
            (IFF_UP | IFF_RUNNING | IFF_BROADCAST)) {
      const auto *ipv4 = reinterpret_cast<const sockaddr_in *>(iface->ifa_addr);
      if (inet_ntop(AF_INET, &ipv4->sin_addr, address, sizeof(address))) {
        break;
      }
    }
  }
  freeifaddrs(interfaces);
  return address;
}
}  // namespace preview::http
