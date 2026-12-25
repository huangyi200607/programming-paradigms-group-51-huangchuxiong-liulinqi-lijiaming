#ifndef DECKBUILDER_COOP_COOP_COMBAT_H_
#define DECKBUILDER_COOP_COOP_COMBAT_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ContentCatalog.h"
#include "Expansion/Upgrade/CardUpgrade.h"
#include "Network/NetProtocol.h"
#include "SoloCombat.h"

namespace deckbuilder::coop {

struct CoopPlayerState {
  Hero hero = Hero::Guard;
  int hp = 0;
  int maxHp = 0;
  int maxEnergy = 3;
  float energy = 3.0f;
  int shield = 0;
  int weak = 0;
  int vulnerable = 0;
  std::vector<solo::HandCard> hand;
  std::vector<expansion::CardInstance> draw;
  std::vector<expansion::CardInstance> discard;
  bool king = false;
  bool biohazard = false;
  bool badge = false;
  bool ring = false;
  bool core = false;
  bool ultimateSeen = false;
  int cardsPlayed = 0;
  bool coreUsed = false;
  int limitedHealsUsed = 0;
  int lastHealRound = 0;
  bool vulnerabilityRefreshed = false;
};

struct CoopInput {
  Encounter encounter = Encounter::Normal;
  Difficulty difficulty = Difficulty::Standard;
  std::array<Hero, 2> heroes{Hero::Guard, Hero::Alchemist};
  std::array<int, 2> hp{80, 70};
  int wins = 0;
  std::array<std::vector<expansion::CardInstance>, 2> deck;
  std::array<std::vector<Relic>, 2> relics;
  std::array<std::optional<std::size_t>, 2> upgradedIndex;
};

class CoopCombat {
 public:
  enum class TurnOwner { P1, P2, Finished };

  CoopCombat() = default;
  CoopCombat(const CoopInput& input, std::uint64_t seed);

  TurnOwner turnOwner() const { return turnOwner_; }
  int round = 1;
  Encounter encounter() const { return encounter_; }
  Difficulty difficulty() const { return difficulty_; }

  CoopPlayerState& player(int index) {
    return players_[static_cast<std::size_t>(index)];
  }
  const CoopPlayerState& player(int index) const {
    return players_[static_cast<std::size_t>(index)];
  }

  std::array<solo::Unit, 2> units{};
  std::size_t unitCount = 0;

  bool canPay(int playerIndex, std::size_t handIndex) const;
  bool playable(int playerIndex, std::size_t handIndex, int target) const;
  bool canTargetSelf(int playerIndex, std::size_t handIndex) const;
  std::optional<solo::PlayResult> play(int playerIndex, std::size_t handIndex,
                                       int target);
  bool endPlayerTurn();

  bool won() const;
  bool lost() const;

  int chooseEnemyTarget(std::size_t enemyIndex) const;
  EnemyIntent intent(std::size_t enemyIndex, int targetPlayer,
                     bool forecast = false) const;
  solo::Hit forecastPoison(const solo::Unit& unit) const;

  solo::EnemyPhaseStart startEnemyPhase();
  solo::Hit tickEnemyPoison(std::size_t index);
  solo::EnemyAction actEnemyStep(std::size_t index, int targetPlayer);
  bool nextRound();
  void advanceToPlayer(int playerIndex);
  solo::Combat makeViewForPlayer(int playerIndex) const;

  net::NetMessage makeStateMessage() const;
  bool applyState(const net::NetMessage& message);
 private:
  std::uint64_t nextRandom();
  unsigned randomBelow(unsigned end);
  void shuffle(std::vector<expansion::CardInstance>& cards);
  void drawTo(CoopPlayerState& p, std::size_t count);
  int smokeTarget() const;

    void initializePlayer(CoopPlayerState& p, Hero hero, int hp, int wins,
                        const std::vector<expansion::CardInstance>& deck,
                        const std::vector<Relic>& relics,
                        std::optional<std::size_t> upgradedIndex);
  void runEnemyPhase();
  solo::Hit receive(CoopPlayerState& p, int incoming);
  solo::EnemyAction actEnemy(std::size_t index, int targetPlayer);

  bool anyBiohazard() const {
    return players_[0].biohazard || players_[1].biohazard;
  }
  bool anyAfflicted() const;

  std::array<CoopPlayerState, 2> players_{};
  Encounter encounter_ = Encounter::Normal;
  Difficulty difficulty_ = Difficulty::Standard;
  TurnOwner turnOwner_ = TurnOwner::P1;
  std::uint64_t random_ = 0;
  void rollUltimate(CoopPlayerState& p);
};

}  // namespace deckbuilder::coop

#endif  // DECKBUILDER_COOP_COOP_COMBAT_H_