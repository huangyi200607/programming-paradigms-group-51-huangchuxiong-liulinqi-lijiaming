#include <iostream>
#include <stdexcept>

#include "Statistics/AdventureHistory.h"
#include "Statistics/HistoryOverview.h"

using namespace deckbuilder;
using namespace deckbuilder::persistence;
using namespace deckbuilder::statistics;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void exerciseOverview() {
  const BattleSummary opening{Encounter::Normal, true, 2, 12};
  const BattleSummary elite{Encounter::Elite, true, 4, 8};
  const BattleSummary victory{Encounter::Boss, true, 5, 1};
  const BattleSummary infectionLoss{Encounter::Infection, false, 3, 0};
  const BattleSummary openingLoss{Encounter::Normal, false, 1, 0};
  const BattleSummary bossLoss{Encounter::Boss, false, 4, 0};
  const std::vector<AdventureHistory> entries{
      {Hero::Guard, Difficulty::Standard, {opening, elite, victory}},
      {Hero::Alchemist, Difficulty::Standard, {opening, infectionLoss}},
      {Hero::Guard, Difficulty::Hell, {openingLoss}},
      {Hero::Alchemist, Difficulty::Hell, {opening, elite, bossLoss}},
      {Hero::Guard, Difficulty::Hell, {opening}}};

  const auto all = summarizeHistory(entries, {});
  require(all.matchingEntries == std::vector<std::size_t>{0, 1, 2, 3} &&
              all.overall.completed == 4 && all.overall.cleared == 1 &&
              all.overall.clearPercent() == 25,
          "overall total or history ordering is wrong");
  require(all.elite.completed == 2 && all.elite.cleared == 1 &&
              all.infection.completed == 1 && all.infection.cleared == 0 &&
              all.beforeBranch == 1,
          "route attempts included an unrelated defeat or lost a boss defeat");

  const auto guard = summarizeHistory(entries, {Hero::Guard, std::nullopt});
  require(guard.matchingEntries == std::vector<std::size_t>{0, 2} &&
              guard.overall.clearPercent() == 50,
          "the hero filter selected the wrong entries");
  const auto standard = summarizeHistory(entries, {std::nullopt, Difficulty::Standard});
  require(standard.matchingEntries == std::vector<std::size_t>{0, 1} &&
              standard.overall.clearPercent() == 50,
          "the difficulty filter selected the wrong entries");
  const auto both = summarizeHistory(entries, {Hero::Alchemist, Difficulty::Standard});
  require(both.matchingEntries == std::vector<std::size_t>{1} &&
              both.overall.clearPercent() == 0 && both.infection.completed == 1,
          "combined filters did not intersect");
  const auto empty = summarizeHistory(entries, {Hero::Alchemist, Difficulty::Novice});
  require(empty.matchingEntries.empty() && !empty.overall.clearPercent() &&
              !summarizeHistory({}, {}).overall.clearPercent(),
          "an empty selection displayed a zero-percent clear rate");
}
}  // namespace

int main() {
  const std::filesystem::path path = "StatisticsTest.history";
  try {
    exerciseOverview();
    solo::Combat combat({Hero::Alchemist, Difficulty::Standard, Encounter::Normal,
                         32, 32, 0, 3, {Card::VenomBlade, Card::ToxicMist,
                                         Card::FumeWard}, true}, 1);
    BattleStatistics stats(Encounter::Normal);
    require(!stats.finish(combat), "unfinished combat was accepted");
    const auto attack = combat.play(0, 0);
    const auto ward = combat.play(1, -1);
    require(attack && ward, "could not play the test cards");
    stats.cardPlayed(*attack);
    stats.cardPlayed(*ward);
    require(combat.startEnemyPhase().has_value(), "could not start enemy phase");
    const auto tick = combat.tickEnemyPoison(0);
    stats.poisonTick(tick);
    const auto action = combat.act(0);
    stats.enemyAction(action);
    combat.hp = 1;
    combat.shield = 0;
    combat.nextRound();
    while (!combat.lost()) {
      require(combat.startEnemyPhase().has_value(), "second enemy phase failed");
      const auto hit = combat.tickEnemyPoison(0);
      stats.poisonTick(hit);
      require(!combat.won(), "test should finish by player defeat");
      stats.enemyAction(combat.act(0));
      if (!combat.lost()) combat.nextRound();
    }
    const auto result = stats.finish(combat);
    require(result && !result->won && result->finalHp == 0 &&
                result->rounds == combat.round && result->cardsPlayed == 2 &&
                result->cardDamage == static_cast<unsigned>(attack->hits[0]) &&
                result->poisonDamage >= static_cast<unsigned>(tick.damage) &&
                result->damageTaken == static_cast<unsigned>(action.hit.damage + 1) &&
                result->blocked == static_cast<unsigned>(action.hit.blocked) &&
                !stats.finish(combat),
            "battle counters or terminal state are wrong");
    AdventureHistory history{Hero::Alchemist, Difficulty::Standard, {*result}};
    require(saveHistory(path, history) == FileStatus::Ok, "history save failed");
    const auto loaded = loadHistory(path);
    require(loaded.status == FileStatus::Ok && loaded.history &&
                loaded.history->hero == history.hero &&
                loaded.history->difficulty == history.difficulty &&
                loaded.history->battles.size() == 1,
            "history reload failed");
    const auto& battle = loaded.history->battles.front();
    require(battle.encounter == result->encounter && battle.won == result->won &&
                battle.rounds == result->rounds && battle.finalHp == result->finalHp &&
                battle.cardsPlayed == result->cardsPlayed &&
                battle.cardDamage == result->cardDamage &&
                battle.poisonDamage == result->poisonDamage &&
                battle.damageTaken == result->damageTaken &&
                battle.healing == result->healing && battle.blocked == result->blocked,
            "history counters changed on disk");
    history.battles.push_back(*result);
    require(!validHistory(history), "history continued after defeat");

    require(writeRecord(path, "DeckBuilderHistory",
                        "1 1 1\n0 0 1 0 -1 0 0 0 0 0\n") == FileStatus::Ok &&
                loadHistory(path).status == FileStatus::Corrupt,
            "negative unsigned counter was accepted");
    std::filesystem::remove(path);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
