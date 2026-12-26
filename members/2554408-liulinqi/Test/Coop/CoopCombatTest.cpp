#include <cstdio>
#include <optional>

#include "ContentCatalog.h"
#include "Coop/CoopCombat.h"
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

namespace deckbuilder {
namespace {

coop::CoopInput standardInput() {
  coop::CoopInput in;
  in.encounter = Encounter::Normal;
  in.difficulty = Difficulty::Standard;
  in.heroes = {Hero::Guard, Hero::Alchemist};
  in.hp = {34, 32};
  in.wins = 0;
  return in;
}

void testInitialState() {
  coop::CoopCombat c(standardInput(), 12345);
  // 敌人血量按单机数值 ×2：Normal 单机 36 -> 72
  CHECK(c.unitCount == 1);
  CHECK(c.units[0].maxHp == 72);
  CHECK(c.units[0].hp == 72);
  CHECK(c.turnOwner() == coop::CoopCombat::TurnOwner::P1);
  CHECK(c.round == 1);
  // 双方各自有手牌（起始抽牌 >=4；绝世牌保底可能 +1）
  CHECK(c.player(0).hand.size() >= 4);
  CHECK(c.player(1).hand.size() >= 4);
  // 双方英雄各自保留
  CHECK(c.player(0).hero == Hero::Guard);
  CHECK(c.player(1).hero == Hero::Alchemist);
}

void testPlayAndTurnOrder() {
  coop::CoopCombat c(standardInput(), 12345);
  auto& p1 = c.player(0);
  p1.energy = 3.0f;
  p1.hand.clear();
  p1.hand.push_back({Card::Slash, solo::Fortune::Middle, false});
  c.units[0].hp = 10;

  auto res = c.play(0, 0, 0);
  CHECK(res.has_value());
  CHECK(c.units[0].hp == 4);  // 挥砍基础 6 伤害
  CHECK(c.turnOwner() == coop::CoopCombat::TurnOwner::P1);

  // P1 结束回合 -> P2
  CHECK(c.endPlayerTurn());
  CHECK(c.turnOwner() == coop::CoopCombat::TurnOwner::P2);

  // P2 结束回合 -> 敌方阶段 -> 下一回合 P1
  CHECK(c.endPlayerTurn());
  CHECK(c.round == 2);
  CHECK(c.turnOwner() == coop::CoopCombat::TurnOwner::P1);
}

void testStateSyncIdempotent() {
  coop::CoopCombat c(standardInput(), 12345);
  auto msg = c.makeStateMessage();

  coop::CoopCombat c2;
  CHECK(c2.applyState(msg));
  auto msg2 = c2.makeStateMessage();

  CHECK(net::serialize(msg) == net::serialize(msg2));

  // 关键字段一致
  CHECK(c2.player(0).hero == c.player(0).hero);
  CHECK(c2.player(1).hero == c.player(1).hero);
  CHECK(c2.player(0).hand == c.player(0).hand);
  CHECK(c2.units[0].hp == c.units[0].hp);
  CHECK(c2.round == c.round);
  CHECK(c2.turnOwner() == c.turnOwner());
}

void testLocalView() {
  coop::CoopCombat c(standardInput(), 12345);
  auto v0 = c.makeViewForPlayer(0);
  auto v1 = c.makeViewForPlayer(1);

  CHECK(v0.hero == c.player(0).hero);
  CHECK(v1.hero == c.player(1).hero);
  CHECK(v0.hand == c.player(0).hand);
  CHECK(v1.hand == c.player(1).hand);
  // 视图不引入新类型：返回的就是 solo::Combat
  CHECK(v0.playerPhase);   // 初始 P1 回合
  CHECK(!v1.playerPhase);
}

void testUltimateGuarantee() {
  // 扫描若干种子，至少有一次触发绝世牌保底
  bool found = false;
  for (std::uint64_t seed = 1; seed <= 300 && !found; ++seed) {
    coop::CoopCombat c(standardInput(), seed);
    if (c.player(0).ultimateSeen || c.player(1).ultimateSeen) found = true;
  }
  CHECK(found);
}

}  // namespace
}  // namespace deckbuilder

int main() {
  deckbuilder::testInitialState();
  deckbuilder::testPlayAndTurnOrder();
  deckbuilder::testStateSyncIdempotent();
  deckbuilder::testLocalView();
  deckbuilder::testUltimateGuarantee();
  if (g_fail == 0) {
    std::printf("CoopCombatTest: all checks passed\n");
    return 0;
  }
  std::printf("CoopCombatTest: %d checks failed\n", g_fail);
  return 1;
}