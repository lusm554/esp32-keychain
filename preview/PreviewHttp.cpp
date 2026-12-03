#include "PreviewHttp.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace preview::http {
namespace {
using Clock = std::chrono::steady_clock;

int listener = -1;
int client = -1;
uint32_t clientAddress;
Clock::time_point acceptedAt;
char request[8192];
size_t received;
Handler route;
std::string responseStorage;
std::string_view response;
char address[INET_ADDRSTRLEN];

void respond(std::string_view requestLine) {
  const size_t methodEnd = requestLine.find(' ');
  const size_t versionStart = requestLine.rfind(' ');
  Response result{400, "Bad request"};
  if (methodEnd != std::string_view::npos && versionStart > methodEnd + 1 &&
      requestLine.substr(versionStart + 1, 7) == "HTTP/1.") {
    result = route(requestLine.substr(0, methodEnd),
                   requestLine.substr(methodEnd + 1, versionStart - methodEnd - 1),
                   clientAddress);
  }
  const char *reason = "OK";
  switch (result.status) {
    case 400: reason = "Bad Request"; break;
    case 404: reason = "Not Found"; break;
    case 500: reason = "Internal Server Error"; break;
  }
  char header[256];
  std::snprintf(header, sizeof(header),
                "HTTP/1.1 %d %s\r\nContent-Type: %s; charset=utf-8\r\n"
                "Content-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                result.status, reason, result.status == 200 ? "text/html" : "text/plain",
                std::strlen(result.body));
  responseStorage = header;
  responseStorage += result.body;
  response = responseStorage;
}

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

bool start(Handler handler) {
  route = handler;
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
    sockaddr_in peer{};
    socklen_t peerLength = sizeof(peer);
    client = accept(listener, reinterpret_cast<sockaddr *>(&peer), &peerLength);
    if (client < 0) {
      return;
    }
    const int yes = 1;
    if (fcntl(client, F_SETFL, O_NONBLOCK) < 0 ||
        setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes)) < 0) {
      closeSocket(client);
      return;
    }
    clientAddress = ntohl(peer.sin_addr.s_addr);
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
    respond(header.substr(0, header.find("\r\n")));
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
