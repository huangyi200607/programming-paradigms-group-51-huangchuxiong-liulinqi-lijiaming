#include <cstdio>

#include "Network/NetProtocol.h"

namespace {
int g_fail = 0;
}  // namespace

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);         \
      ++g_fail;                                                           \
    }                                                                     \
  } while (0)

int main() {
  using namespace deckbuilder::net;

  {
    NetMessage m;
    m.type = "PLAY_CARD";
    m.fields["HAND"] = "2";
    m.fields["TARGET"] = "0";
    const auto line = serialize(m);

    NetMessage parsed;
    CHECK(parseLine(line, parsed));
    CHECK(parsed.type == "PLAY_CARD");
    CHECK(parsed.getInt("HAND", -1) == 2);
    CHECK(parsed.getInt("TARGET", -1) == 0);
  }

  {
    // 字段里出现分隔符和换行，应被替换为空格
    NetMessage m;
    m.type = "TEST";
    m.fields["X"] = "a|b\nc";
    const auto line = serialize(m);
    NetMessage parsed;
    CHECK(parseLine(line, parsed));
    CHECK(parsed.get("X") == "a b c");
  }

  {
    NetMessage empty;
    CHECK(!parseLine("", empty));
  }

  if (g_fail == 0) {
    std::printf("NetProtocolTest: all checks passed\n");
    return 0;
  }
  std::printf("NetProtocolTest: %d checks failed\n", g_fail);
  return 1;
}