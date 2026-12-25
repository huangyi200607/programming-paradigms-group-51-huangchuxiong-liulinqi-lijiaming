#ifndef DECKBUILDER_NETWORK_NET_SESSION_H_
#define DECKBUILDER_NETWORK_NET_SESSION_H_

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Network/NetProtocol.h"

namespace deckbuilder::net {

class NetSession {
 public:
  struct Event {
    enum class Kind { Connected, Message, Disconnected, Error };
    Kind kind = Kind::Error;
    NetMessage message;
    std::string text;
  };

  static NetSession& instance();

  void startup();
  void shutdown();

  bool startHost(std::uint16_t port);
  bool connectToHost(const std::string& ip, std::uint16_t port);
  void disconnectPeer();

  bool send(const NetMessage& message);
  bool isConnected() const { return connected_.load(); }

  bool pollEvent(Event& out);
  std::vector<std::string> localIPv4Addresses() const;

 private:
  NetSession() = default;
  ~NetSession();

  void acceptLoop();
  void receiveLoop();
  void pushEvent(Event event);
  void stopThreads();

  std::atomic<bool> running_{false};
  std::atomic<bool> connected_{false};
  std::atomic<bool> hosting_{false};
  std::uintptr_t listenSocket_{~static_cast<std::uintptr_t>(0)};
  std::uintptr_t peerSocket_{~static_cast<std::uintptr_t>(0)};
  std::thread acceptThread_;
  std::mutex sendMutex_;
  std::mutex recvBufferMutex_;
  std::mutex queueMutex_;
  std::deque<Event> queue_;
  std::string recvBuffer_;
  bool winsockStarted_ = false;
};

}  // namespace deckbuilder::net

#endif