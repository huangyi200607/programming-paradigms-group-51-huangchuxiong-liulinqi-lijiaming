#include "AdventureSave.h"

#include <algorithm>
#include "Expansion/Upgrade/CardUpgrade.h"

namespace deckbuilder {
std::unique_ptr<AdventureRun> AdventureRun::restoreMap(
    const persistence::MapSnapshot& snapshot) {
  if (!persistence::validMap(snapshot)) return nullptr;
  auto run = std::make_unique<AdventureRun>(snapshot.hero, snapshot.difficulty);
  run->hp_ = snapshot.hp;
  run->active_ = snapshot.active;
  run->completedCount_ = static_cast<int>(snapshot.cleared.size());
  std::copy(snapshot.cleared.begin(), snapshot.cleared.end(), run->completed_.begin());
  run->resupplied_ = snapshot.campUsed;
  run->rewards_ = snapshot.rewards;
  run->eventState_ = snapshot.eventState;
  if (snapshot.upgradedDeckIndex) {
    const auto deck = run->battleDeck();
    if (!expansion::canUpgrade({deck[*snapshot.upgradedDeckIndex]})) return nullptr;
    run->upgradedDeckIndex_ = snapshot.upgradedDeckIndex;
  }
  return run;
}
}  // namespace deckbuilder
