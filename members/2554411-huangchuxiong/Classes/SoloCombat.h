#ifndef DECKBUILDER_CLASSES_SOLO_COMBAT_H_
#define DECKBUILDER_CLASSES_SOLO_COMBAT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ContentCatalog.h"

namespace deckbuilder::solo {
enum class Fortune { Upper, Middle, Lower, Legendary };

struct HandCard {
  Card card;
  Fortune fortune;
  bool operator==(const HandCard& other) const {
    return card == other.card && fortune == other.fortune;
  }
};

struct Input {
  Hero hero = Hero::Guard;
  Difficulty difficulty = Difficulty::Standard;
  Encounter encounter = Encounter::Normal;
  int hp = 0;
  int maxHp = 0;
  int wins = 0;
  unsigned handSize = 4;
  std::vector<Card> deck;
  bool preview = false;
};

struct Unit {
  int hp = 0;
  int maxHp = 0;
  int shield = 0;
  int poison = 0;
  int weak = 0;
  int vulnerable = 0;
  bool charged = false;
  bool rageUsed = false;
  bool acted = false;
};

struct Hit {
  int damage = 0;
  int blocked = 0;
};

struct EnemyPhaseStart {
  int ringShield = 0;
};

struct PlayResult {
  std::array<int, 2> hits{};
  int target = -1;
  int blocked = 0;
  int poison = 0;
  int poisonDamage = 0;
  int healed = 0;
  int gainedShield = 0;
  bool core = false;
};

struct EnemyAction {
  EnemyIntent intent{IntentType::Attack, 0};
  Hit hit;
};

float cardCost(const HandCard& card);
std::string energyText(float energy);
int adjusted(int base, Fortune fortune);
const char* fortuneName(Fortune fortune);
std::string cardText(const HandCard& card);
int shieldBashPercent(Fortune fortune);

class Combat {
 public:
  Combat() = default;
  Combat(const Input& input, std::uint64_t seed);

  bool playable(std::size_t index, int target) const;
  bool canTargetSelf(std::size_t index) const;
  bool canPay(std::size_t index) const;
  std::optional<PlayResult> play(std::size_t index, int target);
  EnemyIntent intent(std::size_t index, bool forecast = false) const;
  Hit forecastPoison(const Unit& unit) const;
  Hit tickEnemyPoison(std::size_t index);
  EnemyAction act(std::size_t index);
  bool nextRound();
  std::optional<EnemyPhaseStart> startEnemyPhase();
  bool endTurn();
  bool advanceStart();
  bool won() const;
  bool lost() const { return hp <= 0; }

  Hero hero = Hero::Guard;
  Difficulty difficulty = Difficulty::Standard;
  Encounter encounter = Encounter::Normal;
  int hp = 0;
  int maxHp = 0;
  int round = 1;
  int maxEnergy = 3;
  float energy = 3.0f;
  int shield = 0;
  int weak = 0;
  int vulnerable = 0;
  std::vector<HandCard> hand;
  std::vector<Card> draw;
  std::vector<Card> discard;
  std::array<Unit, 2> units{};
  std::size_t unitCount = 0;
  bool playerPhase = true;
  bool king = false;
  bool biohazard = false;
  bool badge = false;
  bool ring = false;
  bool core = false;

  std::uint64_t signature() const;
  int score() const;

 private:
  std::uint64_t nextRandom();
  unsigned randomBelow(unsigned end);
  void shuffle(std::vector<Card>& cards);
  bool deal(unsigned normalCount, bool rollUltimate);
  int smokeTarget() const;
  void drawTo(std::size_t count);
  Hit receive(int incoming);

  std::uint64_t random_ = 0;
  unsigned hand_size_ = 4;
  bool preview_ = false;
  bool vulnerability_refreshed_ = false;
  bool ultimate_seen_ = false;
  int cards_played_ = 0;
  bool core_used_ = false;
  int limited_heals_used_ = 0;
  int last_heal_round_ = 0;
};

struct Move {
  int index;
  int target;
};

struct Plan {
  Combat start;
  std::uint64_t seed;
  std::vector<Move> moves;
  int attempts;
};

std::optional<Plan> verifyHell(const Input& input, std::uint64_t startingSeed,
                               int limit = 48);
bool replayPlan(Combat state, const std::vector<Move>& moves);

}  // namespace deckbuilder::solo

#endif  // DECKBUILDER_CLASSES_SOLO_COMBAT_H_
