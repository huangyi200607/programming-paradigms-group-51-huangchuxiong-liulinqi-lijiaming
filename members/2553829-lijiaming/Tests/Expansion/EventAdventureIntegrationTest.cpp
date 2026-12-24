#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Statistics/AdventureSession.h"

using namespace deckbuilder;
using namespace deckbuilder::expansion::events;
using namespace deckbuilder::persistence;
using namespace deckbuilder::statistics;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void win(AdventureRun& run, AdventureSession& session, Encounter encounter, bool reward) {
  require(run.startBattle(encounter) && run.resolveBattle(encounter, true) &&
              session.record({encounter, true, 2, run.hp()}),
          "could not arrange game progress");
  if (reward) {
    require(run.claimReward(ContentCatalog::rewardCards(run.hero(), encounter,
                                                         run.difficulty()).front()),
            "could not add a normal battle reward");
  } else {
    require(run.skipReward(), "could not skip a normal battle reward");
  }
}

AdventureRun selectSeed(const AdventureRun& base, std::size_t node, EventId wanted) {
  for (std::uint64_t seed = 0; seed < 1024; ++seed) {
    auto run = base;
    const auto* event = run.openEvent(node, seed);
    if (event && event->id == wanted) return run;
  }
  throw std::runtime_error("no seed generated the requested event");
}

solo::Input combatInput(const AdventureRun& run, Encounter encounter) {
  return {run.hero(), run.difficulty(), encounter, run.hp(), run.maxHp(), run.wins(),
          static_cast<unsigned>(run.battleDeck().size()),
          run.battleDeck(), false, run.upgradedDeckIndex(), run.eventRelics()};
}

void testRelicAndCheckpoint(const std::filesystem::path& path) {
  AdventureRun run(Hero::Guard);
  AdventureSession session(run.hero(), run.difficulty());
  require(!run.canVisitEvent(0) && !run.openEvent(0, 1), "pre-battle event was enabled");
  win(run, session, Encounter::Normal, true);
  require(run.canVisitEvent(0) && !run.canVisitEvent(1), "event nodes unlocked at the wrong stage");
  run = selectSeed(run, 0, EventId::Altar);
  require(run.chooseEvent(0, 0) == ChoiceStatus::Ok && run.hp() == 24 &&
              run.eventRelics() == std::vector<Relic>{Relic::PoisonCore},
          "the event did not apply its cost and relic to the adventure");
  require(saveCheckpoint(path, run, session) == FileStatus::Ok, "rewarded event did not save");
  auto checkpoint = loadCheckpoint(path);
  require(checkpoint.run && checkpoint.session && checkpoint.run->hp() == 24 &&
              checkpoint.run->openEvent(0, 999)->id == EventId::Altar &&
              checkpoint.run->chooseEvent(0, 0) == ChoiceStatus::Resolved &&
              checkpoint.run->hp() == 24,
          "reloading lost the event history or paid a second cost");
  auto& continued = *checkpoint.run;
  require(continued.startBattle(Encounter::Elite), "event prevented entry into a branch");
  solo::Combat battle(combatInput(continued, Encounter::Elite), 17);
  const auto it = std::find_if(battle.hand.begin(), battle.hand.end(),
                               [](const auto& card) { return card.card == Card::ArmorBreak; });
  require(battle.core && battle.badge && battle.ring && it != battle.hand.end(),
          "event relic did not reach the real combat object");
  const auto applied = battle.play(static_cast<std::size_t>(it - battle.hand.begin()), 0);
  require(applied && applied->core, "event relic's passive did not trigger");
  require(continued.retreat(Encounter::Elite), "event branch could not return to the map");
  win(continued, *checkpoint.session, Encounter::Infection, false);
  require(continued.equippedRelics().size() == 3,
          "normal relic unlock duplicated the already owned event relic");
  require(continued.canVisitEvent(1) && continued.takeCampCard() &&
              !continued.canVisitEvent(1),
          "second event not optional before using the camp");
}

void testDeckEditAndPendingSave(const std::filesystem::path& path) {
  AdventureRun run(Hero::Guard, Difficulty::Nightmare);
  AdventureSession session(run.hero(), run.difficulty());
  win(run, session, Encounter::Normal, true);
  run = selectSeed(run, 0, EventId::Traveller);
  require(run.battleDeck().at(5) == Card::Slash, "unexpected reward ordering");
  require(run.chooseEvent(0, 0, 5) == ChoiceStatus::Ok, "selected card could not be traded");
  const auto replacement = run.battleDeck().at(5);
  require(replacement != Card::Slash && run.battleDeck().front() == Card::Slash,
          "trade modified the wrong same-type card");
  win(run, session, Encounter::Elite, true);
  require(run.battleDeck().at(6) == replacement && run.battleDeck().front() == Card::Slash,
          "a later reward shifted the trade to a different permanent card");
  const auto* next = run.openEvent(1, 867);
  require(next != nullptr && saveCheckpoint(path, run, session) == FileStatus::Ok,
          "a pending node could not be saved");
  auto loaded = loadCheckpoint(path);
  require(loaded.run && loaded.session && loaded.run->openEvent(1, 999) == next &&
              !loaded.run->eventSlot(1)->receipt &&
              loaded.run->battleDeck() == run.battleDeck(),
          "saved pending event changed on reload");
  require(loaded.run->chooseEvent(1, 1) == ChoiceStatus::Ok &&
              loaded.run->upgradeAtCamp(0) && loaded.run->upgradedDeckIndex() == 0 &&
              loaded.run->canVisitEvent(1),
          "event settlement blocked camp upgrade or previous results");
  require(saveCheckpoint(path, *loaded.run, *loaded.session) == FileStatus::Ok,
          "combined event and upgrade could not save");
  auto upgraded = loadCheckpoint(path);
  require(upgraded.run && upgraded.run->upgradedDeckIndex() == 0 &&
              upgraded.run->eventSlot(1)->receipt &&
              upgraded.run->chooseEvent(1, 1) == ChoiceStatus::Resolved &&
              upgraded.run->startBattle(Encounter::Boss),
          "saved event and camp upgrade did not survive to the boss");
  solo::Combat boss(combatInput(*upgraded.run, Encounter::Boss), 17);
  require(std::count_if(boss.hand.begin(), boss.hand.end(),
                        [](const auto& card) { return card.upgraded; }) == 1,
          "upgraded instance was lost in the event-adjusted deck");
  upgraded.run->setBattleHealth(0);
  require(upgraded.run->resolveBattle(Encounter::Boss, false) &&
              upgraded.session->record({Encounter::Boss, false, 1, 0}),
          "could not finish the restored adventure for history");
  auto history = upgraded.session->history();
  history.events = upgraded.run->eventState()->events;
  require(saveHistory(path, history) == FileStatus::Ok, "completed event history did not save");
  const auto completed = loadHistory(path);
  require(completed.history && completed.history->events &&
              completed.history->events->slots[0].receipt &&
              completed.history->events->slots[1].receipt,
          "completed event receipts did not survive in adventure history");
}

void testOldSaveAndSeed(const std::filesystem::path& path) {
  require(writeRecord(path, "DeckBuilderCheckpoint", "0 1 34 0 0 0 0 -1\n", 2) ==
              FileStatus::Ok,
          "could not write version 2 fixture");
  auto legacy = loadCheckpoint(path);
  require(legacy.run && !legacy.run->eventState(), "version 2 did not load as an uneventful state");
  AdventureRun run(Hero::Guard, Difficulty::Standard, 123);
  AdventureSession session(run.hero(), run.difficulty());
  require(saveCheckpoint(path, run, session) == FileStatus::Ok, "initial seed did not save");
  auto copy = loadCheckpoint(path);
  require(copy.run && copy.session && copy.run->eventState() &&
              copy.run->eventState()->events.seed == 123,
          "seed changed when restoring before the first event");
  win(run, session, Encounter::Normal, false);
  win(*copy.run, *copy.session, Encounter::Normal, false);
  require(run.openEvent(0, 1) == copy.run->openEvent(0, 2),
          "restoring before the first draw changed a seeded event");
}
}  // namespace

int main() {
  const std::filesystem::path path = "EventAdventureIntegrationTest.save";
  try {
    testRelicAndCheckpoint(path);
    testDeckEditAndPendingSave(path);
    testOldSaveAndSeed(path);
    std::filesystem::remove(path);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
