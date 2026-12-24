#include "AdventureRun.h"
#include "Expansion/Upgrade/CardUpgrade.h"

namespace deckbuilder {
bool AdventureRun::canUpgradeAtCamp() const {
  return difficulty_ != Difficulty::Hell && canResupply() && !upgradedDeckIndex_;
}

bool AdventureRun::upgradeAtCamp(std::size_t index) {
  if (!canUpgradeAtCamp()) return false;
  const auto deck = battleDeck();
  if (index >= deck.size() || !expansion::canUpgrade({deck[index]})) return false;
  upgradedDeckIndex_ = index;
  resupplied_ = true;
  return true;
}
}  // namespace deckbuilder
