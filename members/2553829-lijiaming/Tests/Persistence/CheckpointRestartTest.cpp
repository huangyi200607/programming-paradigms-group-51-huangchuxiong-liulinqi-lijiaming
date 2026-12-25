#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

#include "Statistics/AdventureSession.h"

using namespace deckbuilder;
using namespace deckbuilder::persistence;
using namespace deckbuilder::statistics;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

solo::Input battleInput(const AdventureRun& run, Encounter encounter) {
  return {run.hero(), run.difficulty(), encounter, run.hp(), run.maxHp(),
          run.wins(), run.openingHandSize(), run.battleDeck()};
}

void enemyTurn(solo::Combat& combat, BattleStatistics& stats) {
  require(combat.startEnemyPhase().has_value(), "could not start enemy phase");
  for (std::size_t i = 0; i < combat.unitCount; ++i)
    stats.poisonTick(combat.tickEnemyPoison(i));
  if (combat.won()) return;
  for (std::size_t i = 0; i < combat.unitCount && !combat.lost(); ++i)
    if (combat.units[i].hp > 0) stats.enemyAction(combat.act(i));
  if (!combat.lost()) combat.nextRound();
}

void saveOpening(const std::filesystem::path& slot) {
  require(loadCheckpoint(slot).status == FileStatus::Missing, "test slot should be empty");
  AdventureRun run(Hero::Guard, Difficulty::Hell);
  AdventureSession session(run.hero(), run.difficulty());
  require(saveCheckpoint(slot, run, session) == FileStatus::Ok, "initial write failed");
  require(run.startBattle(Encounter::Normal), "normal battle unavailable");
  const auto plan = solo::verifyHell(battleInput(run, Encounter::Normal), 17);
  require(plan.has_value(), "no opening victory plan");
  auto combat = plan->start;
  BattleStatistics stats(Encounter::Normal);
  for (const auto move : plan->moves) {
    if (move.index < 0) {
      enemyTurn(combat, stats);
    } else {
      const auto event = combat.play(static_cast<std::size_t>(move.index), move.target);
      require(event.has_value(), "opening plan used an invalid card");
      stats.cardPlayed(*event);
    }
  }
  const auto battle = stats.finish(combat);
  require(battle && battle->won && battle->cardsPlayed > 0, "opening victory missing");
  run.setBattleHealth(combat.hp);
  require(run.resolveBattle(Encounter::Normal, battle->won) && session.record(*battle),
          "opening battle result was rejected");
  const auto card = ContentCatalog::rewardCards(run.hero(), Encounter::Normal,
                                               run.difficulty()).front();
  require(run.claimReward(card), "opening reward was rejected");
  require(saveCheckpoint(slot, run, session) == FileStatus::Ok, "overwrite failed");
}

void resumeAndFinish(const std::filesystem::path& slot,
                     const std::filesystem::path& historyPath) {
  auto loaded = loadCheckpoint(slot);
  require(loaded.status == FileStatus::Ok && loaded.run && loaded.session,
          "new process could not reload the checkpoint");
  auto& run = *loaded.run;
  auto& session = *loaded.session;
  const auto card = ContentCatalog::rewardCards(run.hero(), Encounter::Normal,
                                               run.difficulty()).front();
  const auto& past = session.history().battles;
  require(run.hp() > 0 && run.wins() == 1 && run.rewards() == std::vector<Card>{card} &&
              run.canStart(Encounter::Elite) && run.canStart(Encounter::Infection) &&
              past.size() == 1 && past.front().won &&
              past.front().finalHp == run.hp() && past.front().cardsPlayed > 0,
          "checkpoint did not restore progress and first battle statistics");

  {
    std::ofstream out(slot, std::ios::binary | std::ios::app);
    out << 'x';
    out.close();
    require(bool(out), "could not write corrupt test fixture");
  }
  const auto corrupt = loadCheckpoint(slot);
  require(corrupt.status == FileStatus::Corrupt && !corrupt.run && !corrupt.session &&
              run.startBattle(Encounter::Infection),
          "corrupt checkpoint returned state or stopped the active run");

  solo::Combat combat(battleInput(run, Encounter::Infection), 17);
  BattleStatistics stats(Encounter::Infection);
  for (int turn = 0; turn < 30 && !combat.lost(); ++turn) enemyTurn(combat, stats);
  const auto battle = stats.finish(combat);
  require(battle && !battle->won && battle->damageTaken > 0,
          "test did not reach a real defeat");
  run.setBattleHealth(combat.hp);
  require(run.resolveBattle(Encounter::Infection, battle->won) &&
              run.phase() == AdventureRun::Phase::Defeat && session.record(*battle) &&
              !session.record(*battle) && !stats.finish(combat),
          "terminal result was rejected or accepted twice");
  require(saveHistory(historyPath, session.history()) == FileStatus::Ok,
          "could not write the combined history");
}

void verifyHistory(const std::filesystem::path& path) {
  const auto loaded = loadHistory(path);
  require(loaded.status == FileStatus::Ok && loaded.history &&
              loaded.history->battles.size() == 2,
          "new process could not read the combined history");
  const auto& battles = loaded.history->battles;
  require(battles.front().encounter == Encounter::Normal && battles.front().won &&
              battles.front().cardsPlayed > 0 &&
              battles.back().encounter == Encounter::Infection && !battles.back().won &&
              battles.back().damageTaken > 0,
          "history lost the outcomes or counters from either process");
}
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc != 2) throw std::runtime_error("expected save, resume, or verify");
    const std::string_view stage(argv[1]);
    const std::filesystem::path slot = "adventure.save";
    const std::filesystem::path historyPath = "completed.history";
    if (stage == "save") saveOpening(slot);
    else if (stage == "resume") resumeAndFinish(slot, historyPath);
    else if (stage == "verify") verifyHistory(historyPath);
    else throw std::runtime_error("unknown test stage");
    std::cout << stage << " passed\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
