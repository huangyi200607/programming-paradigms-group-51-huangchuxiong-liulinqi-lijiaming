#include "Network/NetProtocol.h"

#include <cstdlib>
#include <sstream>

namespace deckbuilder::net {

namespace {
std::string sanitize(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  for (char c : value) {
    if (c == '\n' || c == '\r' || c == '|')
      out.push_back(' ');
    else
      out.push_back(c);
  }
  return out;
}
}  // namespace

std::string NetMessage::get(const std::string& key,
                            const std::string& fallback) const {
  const auto it = fields.find(key);
  return it == fields.end() ? fallback : it->second;
}

int NetMessage::getInt(const std::string& key, int fallback) const {
  const auto value = get(key);
  if (value.empty()) return fallback;
  char* end = nullptr;
  const long parsed = std::strtol(value.c_str(), &end, 10);
  return (end && *end == '\0') ? static_cast<int>(parsed) : fallback;
}

unsigned long long NetMessage::getU64(
    const std::string& key, unsigned long long fallback) const {
  const auto value = get(key);
  if (value.empty()) return fallback;
  char* end = nullptr;
  const unsigned long long parsed =
      std::strtoull(value.c_str(), &end, 10);
  return (end && *end == '\0') ? parsed : fallback;
}

std::string serialize(const NetMessage& message) {
  std::ostringstream out;
  out << sanitize(message.type);
  for (const auto& [key, value] : message.fields) {
    out << '|' << sanitize(key) << '=' << sanitize(value);
  }
  return out.str();
}

bool parseLine(const std::string& line, NetMessage& out) {
  if (line.empty()) return false;
  out = NetMessage{};
  std::size_t start = 0;
  bool first = true;
  while (start <= line.size()) {
    const std::size_t pos = line.find('|', start);
    const std::string token =
        line.substr(start, pos == std::string::npos ? std::string::npos
                                                    : pos - start);
    if (first) {
      out.type = token;
      first = false;
    } else if (!token.empty()) {
      const std::size_t eq = token.find('=');
      if (eq != std::string::npos)
        out.fields[token.substr(0, eq)] = token.substr(eq + 1);
    }
    if (pos == std::string::npos) break;
    start = pos + 1;
  }
  return !out.type.empty();
}

}  // namespace deckbuilder::net