#pragma once

#include <array>
#include <vector>

#include "ContentCatalog.h"

namespace deckbuilder {
class AdventureRun {
 public:
  enum class Phase { Map, Battle, Reward, Victory, Defeat };

  explicit AdventureRun(Hero selection,
                        Difficulty difficulty = Difficulty::Standard);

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

  void takeDamage(int amount);
  void setBattleHealth(int hp);
  unsigned openingHandSize() const;
  std::vector<Card> battleDeck() const;

 private:
  static constexpr unsigned BaseHandSize = 4;

  void recordVictory();

  Hero hero_;
  Difficulty difficulty_;
  int hp_;
  Phase phase_ = Phase::Map;
  Encounter active_ = Encounter::Normal;
  std::array<Encounter, 3> completed_{};
  int completedCount_ = 0;
  bool resupplied_ = false;
  std::vector<Card> rewards_;
};
}  // namespace deckbuilder
