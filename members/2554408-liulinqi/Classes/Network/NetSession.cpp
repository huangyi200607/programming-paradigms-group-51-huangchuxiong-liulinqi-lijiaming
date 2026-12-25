#include "Network/NetSession.h"

#include <algorithm>
#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace deckbuilder::net {

namespace {
SocketHandle toSocket(std::uintptr_t value) {
  return static_cast<SocketHandle>(value);
}
std::uintptr_t fromSocket(SocketHandle value) {
  return static_cast<std::uintptr_t>(value);
}
void closeSocket(SocketHandle sock) {
  if (sock == kInvalidSocket) return;
#if defined(_WIN32)
  shutdown(sock, SD_BOTH);
  closesocket(sock);
#else
  shutdown(sock, SHUT_RDWR);
  close(sock);
#endif
}
bool sendAll(SocketHandle sock, const std::string& data) {
  std::size_t sent = 0;
  while (sent < data.size()) {
    const int n = ::send(sock, data.data() + sent,
                         static_cast<int>(data.size() - sent), 0);
    if (n <= 0) return false;
    sent += static_cast<std::size_t>(n);
  }
  return true;
}
}  // namespace

NetSession& NetSession::instance() {
  static NetSession session;
  return session;
}

NetSession::~NetSession() { shutdown(); }

void NetSession::startup() {
  if (winsockStarted_) return;
#if defined(_WIN32)
  WSADATA data{};
  if (WSAStartup(MAKEWORD(2, 2), &data) == 0) winsockStarted_ = true;
#endif
  running_.store(true);
}

void NetSession::shutdown() {
  stopThreads();
#if defined(_WIN32)
  if (winsockStarted_) {
    WSACleanup();
    winsockStarted_ = false;
  }
#endif
}

void NetSession::stopThreads() {
  running_.store(false);
  hosting_.store(false);
  connected_.store(false);
  const auto listenSock = toSocket(listenSocket_);
  const auto peerSock = toSocket(peerSocket_);
  listenSocket_ = ~static_cast<std::uintptr_t>(0);
  peerSocket_ = ~static_cast<std::uintptr_t>(0);
  closeSocket(listenSock);
  closeSocket(peerSock);
  if (acceptThread_.joinable()) acceptThread_.join();
}

bool NetSession::startHost(std::uint16_t port) {
  startup();
  stopThreads();
  running_.store(true);
  SocketHandle sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock == kInvalidSocket) return false;
  int reuse = 1;
  setsockopt(sock, SOL_SOCKET, SO_REUSEADDR,
             reinterpret_cast<const char*>(&reuse), sizeof(reuse));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);
  if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
      listen(sock, 1) != 0) {
    closeSocket(sock);
    return false;
  }
  listenSocket_ = fromSocket(sock);
  hosting_.store(true);
  acceptThread_ = std::thread([this] { acceptLoop(); });
  return true;
}

void NetSession::acceptLoop() {
  const auto listenSock = toSocket(listenSocket_);
  sockaddr_in peer{};
#if defined(_WIN32)
  int len = sizeof(peer);
#else
  socklen_t len = sizeof(peer);
#endif
  const SocketHandle client =
      accept(listenSock, reinterpret_cast<sockaddr*>(&peer), &len);
  if (!running_.load()) {
    closeSocket(client);
    return;
  }
  if (client == kInvalidSocket) {
    pushEvent({Event::Kind::Error, {}, "accept failed"});
    return;
  }
  peerSocket_ = fromSocket(client);
  hosting_.store(false);
  connected_.store(true);
  {
    std::lock_guard<std::mutex> lock(recvBufferMutex_);
    recvBuffer_.clear();
  }
  pushEvent({Event::Kind::Connected, {}, "guest connected"});
  receiveLoop();   
}

bool NetSession::connectToHost(const std::string& ip, std::uint16_t port) {
  startup();
  stopThreads();
  running_.store(true);

  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* result = nullptr;
  if (getaddrinfo(ip.c_str(), std::to_string(port).c_str(), &hints, &result) !=
          0 ||
      !result) {
    pushEvent({Event::Kind::Error, {}, "invalid address"});
    return false;
  }
  SocketHandle sock = ::socket(result->ai_family, result->ai_socktype,
                               result->ai_protocol);
  if (sock == kInvalidSocket) {
    freeaddrinfo(result);
    pushEvent({Event::Kind::Error, {}, "socket failed"});
    return false;
  }

#if defined(_WIN32)
  u_long nonBlocking = 1;
  ioctlsocket(sock, FIONBIO, &nonBlocking);
#endif
  const int rc =
      connect(sock, result->ai_addr, static_cast<int>(result->ai_addrlen));
  freeaddrinfo(result);
  bool ok = (rc == 0);
  if (!ok) {
#if defined(_WIN32)
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(sock, &writeSet);
    timeval timeout{3, 0};
    const int selected = select(0, nullptr, &writeSet, nullptr, &timeout);
    if (selected > 0) {
      int soError = 0;
      int len = sizeof(soError);
      getsockopt(sock, SOL_SOCKET, SO_ERROR,
                 reinterpret_cast<char*>(&soError), &len);
      ok = (soError == 0);
    }
    u_long blocking = 0;
    ioctlsocket(sock, FIONBIO, &blocking);
#endif
  }
  if (!ok) {
    closeSocket(sock);
    pushEvent({Event::Kind::Error, {}, "connect timeout"});
    return false;
  }

  peerSocket_ = fromSocket(sock);
  connected_.store(true);
  {
    std::lock_guard<std::mutex> lock(recvBufferMutex_);
    recvBuffer_.clear();
  }
  pushEvent({Event::Kind::Connected, {}, "connected to host"});
  acceptThread_ = std::thread([this] { receiveLoop(); });
  return true;
}

void NetSession::receiveLoop() {
  const auto sock = toSocket(peerSocket_);
  char buffer[4096];
  while (running_.load() && connected_.load()) {
    const int n = ::recv(sock, buffer, sizeof(buffer), 0);
    if (n <= 0) {
      if (connected_.exchange(false))
        pushEvent({Event::Kind::Disconnected, {}, "peer disconnected"});
      break;
    }
    std::vector<std::string> lines;
    {
      std::lock_guard<std::mutex> lock(recvBufferMutex_);
      recvBuffer_.append(buffer, buffer + n);
      std::size_t pos = 0;
      while ((pos = recvBuffer_.find('\n')) != std::string::npos) {
        std::string line = recvBuffer_.substr(0, pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(std::move(line));
        recvBuffer_.erase(0, pos + 1);
      }
    }
    for (const auto& line : lines) {
      NetMessage msg;
      if (parseLine(line, msg))
        pushEvent({Event::Kind::Message, std::move(msg), ""});
    }
  }
}

void NetSession::disconnectPeer() { stopThreads(); }

bool NetSession::send(const NetMessage& message) {
  if (!connected_.load()) return false;
  const auto sock = toSocket(peerSocket_);
  if (sock == kInvalidSocket) return false;
  const std::string payload = serialize(message) + "\n";
  std::lock_guard<std::mutex> lock(sendMutex_);
  return sendAll(sock, payload);
}

bool NetSession::pollEvent(Event& out) {
  std::lock_guard<std::mutex> lock(queueMutex_);
  if (queue_.empty()) return false;
  out = std::move(queue_.front());
  queue_.pop_front();
  return true;
}

void NetSession::pushEvent(Event event) {
  std::lock_guard<std::mutex> lock(queueMutex_);
  queue_.push_back(std::move(event));
}

std::vector<std::string> NetSession::localIPv4Addresses() const {
  std::vector<std::string> result;
  char hostName[256] = {};
  if (gethostname(hostName, sizeof(hostName)) != 0) return result;
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* info = nullptr;
  if (getaddrinfo(hostName, nullptr, &hints, &info) != 0) return result;
  for (addrinfo* p = info; p; p = p->ai_next) {
    char ip[INET_ADDRSTRLEN] = {};
    const auto* addr = reinterpret_cast<sockaddr_in*>(p->ai_addr);
    if (inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip))) {
      std::string s(ip);
      if (s.rfind("127.", 0) != 0) result.push_back(s);
    }
  }
  freeaddrinfo(info);
  std::sort(result.begin(), result.end());
  result.erase(std::unique(result.begin(), result.end()), result.end());
  return result;
}

}  // namespace deckbuilder::net