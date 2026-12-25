#ifndef DECKBUILDER_NETWORK_NET_PROTOCOL_H_
#define DECKBUILDER_NETWORK_NET_PROTOCOL_H_

#include <map>
#include <string>

namespace deckbuilder::net {

struct NetMessage {
  std::string type;
  std::map<std::string, std::string> fields;

  std::string get(const std::string& key, const std::string& fallback = "") const;
  int getInt(const std::string& key, int fallback = 0) const;
  unsigned long long getU64(const std::string& key,
                            unsigned long long fallback = 0) const;
};

std::string serialize(const NetMessage& message);
bool parseLine(const std::string& line, NetMessage& out);

}  // namespace deckbuilder::net

#endif