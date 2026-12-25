#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Statistics/AdventureSession.h"

using namespace deckbuilder;
using namespace deckbuilder::persistence;
using namespace deckbuilder::statistics;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void exerciseRoute(const std::filesystem::path& path, Encounter branch, Hero hero,
                   bool takeCard) {
  AdventureRun run(hero, Difficulty::Nightmare);
  AdventureSession session(run.hero(), run.difficulty());
  for (auto encounter : {Encounter::Normal, branch}) {
    require(run.startBattle(encounter), "could not start encounter");
    run.takeDamage(7);
    require(saveCheckpoint(path, run, session) == FileStatus::Corrupt,
            "mid-battle checkpoint was accepted");
    require(run.resolveBattle(encounter, true) &&
                session.record({encounter, true, 3, run.hp(), 4, 23, 1, 7, 0, 2}),
            "could not collect a victory");
    const auto reward = ContentCatalog::rewardCards(hero, encounter, run.difficulty());
    require(run.claimReward(reward.front()), "could not claim route reward");
  }
  require(takeCard ? run.takeCampCard() : run.restAtCamp(), "camp action failed");
  require(run.startBattle(Encounter::Boss) && run.retreat(Encounter::Boss),
          "boss retreat failed");

  AdventureSession wrong(hero, run.difficulty());
  require(saveCheckpoint(path, run, wrong) == FileStatus::Corrupt,
          "incomplete statistics were saved as a complete checkpoint");
  require(saveCheckpoint(path, run, session) == FileStatus::Ok,
          "checkpoint write failed");

  auto loaded = loadCheckpoint(path);
  require(loaded.status == FileStatus::Ok && loaded.run && loaded.session,
          "checkpoint load failed");
  auto& restored = *loaded.run;
  require(restored.phase() == AdventureRun::Phase::Map &&
              restored.hero() == run.hero() && restored.difficulty() == run.difficulty() &&
              restored.wins() == 2 && restored.hp() == run.hp() &&
              restored.activeEncounter() == Encounter::Boss &&
              restored.hasCleared(Encounter::Normal) && restored.hasCleared(branch) &&
              restored.rewards() == run.rewards() && restored.battleDeck() == run.battleDeck() &&
              restored.openingHandSize() == run.openingHandSize() && !restored.canResupply(),
          "restored map differs from saved map");
  const auto& partial = loaded.session->history().battles;
  require(partial.size() == 2 && partial[1].encounter == branch &&
              partial[1].cardsPlayed == 4 && partial[1].blocked == 2,
          "pre-save battle counters were lost");
  require(restored.startBattle(Encounter::Boss) &&
              restored.resolveBattle(Encounter::Boss, true) &&
              loaded.session->record({Encounter::Boss, true, 4, restored.hp()}) &&
              validHistory(loaded.session->history()) &&
              !loaded.session->record({Encounter::Boss, true, 4, restored.hp()}),
          "could not complete restored adventure or duplicate result accepted");
}
}  // namespace

int main() {
  const std::filesystem::path path = "AdventureRestoreTest.checkpoint";
  try {
    exerciseRoute(path, Encounter::Elite, Hero::Guard, true);
    exerciseRoute(path, Encounter::Infection, Hero::Alchemist, false);
    MapSnapshot invalid;
    require(!AdventureRun::restoreMap(invalid), "zero HP map was restored");
    require(writeRecord(path, "DeckBuilderCheckpoint", "0 1 30 0 0 0 0\nextra") ==
                FileStatus::Ok &&
                loadCheckpoint(path).status == FileStatus::Corrupt,
            "trailing checkpoint statistics were accepted");
    std::filesystem::remove(path);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
