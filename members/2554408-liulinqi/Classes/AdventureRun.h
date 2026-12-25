#pragma once

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "ContentCatalog.h"
#include "Expansion/Events/RunEvents.h"

#include <map>
#include <string>


namespace deckbuilder {
namespace persistence {
struct MapSnapshot;
}
class AdventureRun {
 public:
  enum class Phase { Map, Battle, Reward, Victory, Defeat };

  explicit AdventureRun(Hero selection,
                        Difficulty difficulty = Difficulty::Standard,
                        std::optional<std::uint64_t> eventSeed = std::nullopt);
  static std::unique_ptr<AdventureRun> restoreMap(
      const persistence::MapSnapshot& snapshot);

  std::map<std::string, std::string> exportState() const;
  bool importState(const std::map<std::string, std::string>& state,
                   bool sharedOnly = false);

  Hero hero() const { return hero_; }
  int hp() const { return hp_; }
  Difficulty difficulty() const { return difficulty_; }
  int maxHp() const { return ContentCatalog::heroMaxHp(hero_, difficulty_); }
  int campHeal() const {
    return ContentCatalog::difficulty(difficulty_).campHeal;
  }
  const char* heroName() const { return ContentCatalog::hero(hero_).name; }
  const char* relic() const { return ContentCatalog::hero(hero_).relic; }
  int wins() const { return completedCount_; }
  Phase phase() const { return phase_; }
  Encounter activeEncounter() const { return active_; }
  const std::vector<Card>& rewards() const { return rewards_; }

  bool canStart(Encounter encounter) const;
  bool hasCleared(Encounter encounter) const;
  bool startBattle(Encounter encounter);
  bool retreat(Encounter encounter);
  bool resolveBattle(Encounter encounter, bool won);
  bool claimReward(Card choice);
  bool skipReward();
  bool canResupply() const;
  Card branchSupply() const;
  bool restAtCamp();
  bool takeCampCard();
  bool canUpgradeAtCamp() const;
  bool upgradeAtCamp(std::size_t index);
  std::optional<std::size_t> upgradedDeckIndex() const { return upgradedDeckIndex_; }

  bool canVisitEvent(std::size_t node) const;
  const expansion::events::EventSlot* eventSlot(std::size_t node) const;
  const expansion::events::AdventureEvent* openEvent(std::size_t node, std::uint64_t seed);
  expansion::events::ChoiceStatus checkEventChoice(
      std::size_t node, std::size_t choice,
      std::optional<std::size_t> card = std::nullopt) const;
  expansion::events::ChoiceStatus chooseEvent(
      std::size_t node, std::size_t choice,
      std::optional<std::size_t> card = std::nullopt);
  const std::optional<expansion::events::RunEventState>& eventState() const { return eventState_; }
  std::vector<Relic> eventRelics() const;
  std::vector<Relic> equippedRelics() const;

  void takeDamage(int amount);
  void setBattleHealth(int hp);
  unsigned openingHandSize() const;
  std::vector<Card> battleDeck() const;


 private:
  static constexpr unsigned BaseHandSize = 4;

  void recordVictory();
  expansion::events::EventContext eventContext() const;

  Hero hero_;
  Difficulty difficulty_;
  int hp_;
  Phase phase_ = Phase::Map;
  Encounter active_ = Encounter::Normal;
  std::array<Encounter, 3> completed_{};
  int completedCount_ = 0;
  bool resupplied_ = false;
  std::vector<Card> rewards_;
  std::optional<std::size_t> upgradedDeckIndex_;
  std::optional<expansion::events::RunEventState> eventState_;
};
}  // namespace deckbuilder
