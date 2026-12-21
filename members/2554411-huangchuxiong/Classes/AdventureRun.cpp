#include "AdventureRun.h"

#include <algorithm>

namespace deckbuilder {
AdventureRun::AdventureRun(Hero selection, Difficulty difficulty)
    : hero_(selection),
      difficulty_(difficulty),
      hp_(ContentCatalog::heroMaxHp(selection, difficulty)) {}

bool AdventureRun::canStart(Encounter encounter) const {
  if (phase_ != Phase::Map || hp_ == 0) return false;

  switch (completedCount_) {
    case 0:
      return encounter == Encounter::Normal;
    case 1:
      return encounter == Encounter::Elite || encounter == Encounter::Infection;
    case 2:
      return encounter == Encounter::Boss;
    default:
      return false;
  }
}

bool AdventureRun::hasCleared(Encounter encounter) const {
  const auto end = completed_.begin() + completedCount_;
  return std::find(completed_.begin(), end, encounter) != end;
}

bool AdventureRun::startBattle(Encounter encounter) {
  if (!canStart(encounter)) return false;
  active_ = encounter;
  phase_ = Phase::Battle;
  return true;
}

bool AdventureRun::retreat(Encounter encounter) {
  if (phase_ != Phase::Battle || encounter != active_ || hp_ == 0) return false;
  phase_ = Phase::Map;
  return true;
}

bool AdventureRun::resolveBattle(Encounter encounter, bool won) {
  if (phase_ != Phase::Battle || encounter != active_ || (won && hp_ == 0))
    return false;

  if (won && ContentCatalog::difficulty(difficulty_).healsAfterVictory)
    hp_ = maxHp();
  if (!won) {
    phase_ = Phase::Defeat;
  } else if (active_ == Encounter::Boss) {
    recordVictory();
    phase_ = Phase::Victory;
  } else {
    phase_ = Phase::Reward;
  }
  return true;
}

bool AdventureRun::claimReward(Card choice) {
  if (phase_ != Phase::Reward) return false;
  const auto choices = ContentCatalog::rewardCards(hero_, active_, difficulty_);
  if (std::find(choices.begin(), choices.end(), choice) == choices.end())
    return false;

  rewards_.push_back(choice);
  return skipReward();
}

bool AdventureRun::skipReward() {
  if (phase_ != Phase::Reward) return false;
  recordVictory();
  phase_ = Phase::Map;
  return true;
}

bool AdventureRun::canResupply() const {
  return !resupplied_ && canStart(Encounter::Boss);
}

Card AdventureRun::branchSupply() const {
  if (hero_ == Hero::Guard)
    return hasCleared(Encounter::Elite) ? Card::ShieldBash : Card::WarCry;
  return hasCleared(Encounter::Elite) ? Card::SmokeScreen : Card::Catalyst;
}

bool AdventureRun::restAtCamp() {
  if (!canResupply() || campHeal() <= 0 || hp_ == maxHp()) return false;
  hp_ = std::min(maxHp(), hp_ + campHeal());
  resupplied_ = true;
  return true;
}

bool AdventureRun::takeCampCard() {
  if (!canResupply()) return false;
  rewards_.push_back(branchSupply());
  resupplied_ = true;
  return true;
}

void AdventureRun::takeDamage(int amount) {
  if (phase_ == Phase::Battle && amount > 0) hp_ = std::max(0, hp_ - amount);
}

void AdventureRun::setBattleHealth(int hp) {
  if (phase_ == Phase::Battle) hp_ = std::clamp(hp, 0, maxHp());
}

unsigned AdventureRun::openingHandSize() const {
  return rewards_.empty() ? BaseHandSize : BaseHandSize + 1;
}

std::vector<Card> AdventureRun::battleDeck() const {
  const auto& base = ContentCatalog::hero(hero_).startingDeck;
  const auto afterOpeningHand = base.begin() + BaseHandSize;
  std::vector<Card> deck(base.begin(), afterOpeningHand);
  // The current prototype draws the fifth card after earning a reward.
  deck.insert(deck.end(), rewards_.rbegin(), rewards_.rend());
  deck.insert(deck.end(), afterOpeningHand, base.end());
  return deck;
}

void AdventureRun::recordVictory() {
  completed_[completedCount_] = active_;
  ++completedCount_;
}
}  // namespace deckbuilder
