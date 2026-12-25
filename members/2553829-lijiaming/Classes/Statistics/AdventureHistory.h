#pragma once

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <vector>

#include "Persistence/RecordFile.h"
#include "Expansion/Events/EventManager.h"
#include "SoloCombat.h"

namespace deckbuilder::statistics {
struct BattleSummary {
  Encounter encounter;
  bool won;
  int rounds;
  int finalHp;
  std::uint64_t cardsPlayed = 0;
  std::uint64_t cardDamage = 0;
  std::uint64_t poisonDamage = 0;
  std::uint64_t damageTaken = 0;
  std::uint64_t healing = 0;
  std::uint64_t blocked = 0;
};

class BattleStatistics {
 public:
  explicit BattleStatistics(Encounter encounter);
  void cardPlayed(const solo::PlayResult& result);
  void poisonTick(const solo::Hit& hit);
  void enemyAction(const solo::EnemyAction& action);
  std::optional<BattleSummary> finish(const solo::Combat& combat);

 private:
  BattleSummary summary_;
  bool finished_ = false;
};

struct AdventureHistory {
  Hero hero;
  Difficulty difficulty;
  std::vector<BattleSummary> battles;
  std::optional<expansion::events::EventState> events;
};

struct HistoryRead {
  persistence::FileStatus status;
  std::optional<AdventureHistory> history;
};

bool validHistory(const AdventureHistory& history);
bool validBattleSequence(const AdventureHistory& history);
void writeBattle(std::ostream& out, const BattleSummary& battle);
bool readBattle(std::istream& in, BattleSummary& battle);
persistence::FileStatus saveHistory(const std::filesystem::path& path,
                                    const AdventureHistory& history);
HistoryRead loadHistory(const std::filesystem::path& path);
}  // namespace deckbuilder::statistics
