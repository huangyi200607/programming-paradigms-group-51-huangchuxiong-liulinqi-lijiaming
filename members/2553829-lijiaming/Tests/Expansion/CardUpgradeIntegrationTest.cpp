#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Statistics/AdventureSession.h"

using namespace deckbuilder;
using namespace deckbuilder::persistence;
using namespace deckbuilder::statistics;
using namespace deckbuilder::solo;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

Combat singleCard(Card type, bool upgraded) {
  const Input input{Hero::Guard, Difficulty::Standard, Encounter::Boss,
                    34, 34, 0, 1, {type}, false,
                    upgraded ? std::optional<std::size_t>{0} : std::nullopt};
  return Combat(input, 17);
}

void verifyBattleValues() {
  auto slash = singleCard(Card::Slash, false);
  auto slashPlus = singleCard(Card::Slash, true);
  const auto fortune = slash.hand.front().fortune;
  require(slashPlus.hand.front().fortune == fortune &&
              slash.signature() != slashPlus.signature(), "upgrade changed fortune or not signature");
  const auto hit = slash.play(0, 0);
  const auto enhancedHit = slashPlus.play(0, 0);
  require(hit && hit->hits[0] == adjusted(6, fortune) && enhancedHit &&
              enhancedHit->hits[0] == adjusted(8, fortune),
          "direct damage did not match base or upgraded values");

  auto shield = singleCard(Card::RaiseShield, true);
  const auto shieldGrade = shield.hand.front().fortune;
  const auto defense = shield.play(0, -1);
  require(defense && defense->gainedShield == adjusted(8, shieldGrade),
          "upgraded shield did not reach the battle state");

  auto poison = singleCard(Card::ToxicMist, true);
  const auto poisonGrade = poison.hand.front().fortune;
  const auto toxin = poison.play(0, 0);
  require(toxin && toxin->poison == adjusted(5, poisonGrade) &&
              poison.units[0].poison == toxin->poison,
          "upgraded poison did not reach the enemy");

  auto burst = singleCard(Card::Burst, true);
  const float expectedCost = cardCost({Card::Burst, burst.hand.front().fortune}) - 0.5f;
  burst.energy = expectedCost;
  require(burst.play(0, 0).has_value() && burst.energy == 0,
          "upgraded card did not pay the expected half-energy discount");

  auto bash = singleCard(Card::ShieldBash, true);
  bash.shield = 10;
  const int expectedBash = ContentCatalog::shieldBashDamage(
      bash.shield, shieldBashPercent(bash.hand.front().fortune) + 20);
  const auto bashHit = bash.play(0, 0);
  require(bashHit && bashHit->hits[0] == expectedBash && bash.shield == 10,
          "upgraded shield bash changed the shield or dealt the wrong damage");

  Combat cry({Hero::Guard, Difficulty::Standard, Encounter::Boss, 34, 34, 0, 1,
              {Card::WarCry, Card::Slash, Card::RaiseShield}, true, 0}, 17);
  require(cry.play(0, -1).has_value() && cry.hand.size() == 2,
          "upgraded WarCry did not draw twice");
}

void verifyReshuffle() {
  const Input input{Hero::Guard, Difficulty::Standard, Encounter::Boss, 34, 34,
                    0, 2, {Card::Slash, Card::Slash}, false, 1};
  Combat combat(input, 17);
  for (int round = 0; round < 2; ++round) {
    const auto upgraded = std::find_if(combat.hand.begin(), combat.hand.end(),
        [](const HandCard& card) { return card.card == Card::Slash && card.upgraded; });
    require(upgraded != combat.hand.end() && std::count_if(combat.hand.begin(), combat.hand.end(),
        [](const HandCard& card) { return card.card == Card::Slash && !card.upgraded; }) == 1,
        "same-type instance was upgraded or reshuffle lost the upgrade");
    const auto index = static_cast<std::size_t>(upgraded - combat.hand.begin());
    require(combat.play(index, 0).has_value() && combat.discard.size() == 1 &&
                combat.discard.front().upgraded && combat.endTurn(),
            "played upgrade did not enter or leave the discard pile normally");
  }
}

void prepareCamp(AdventureRun& run, AdventureSession& session) {
  for (const auto encounter : {Encounter::Normal, Encounter::Elite}) {
    require(run.startBattle(encounter), "could not open stage");
    run.takeDamage(1);
    require(run.resolveBattle(encounter, true) &&
                session.record({encounter, true, 2, run.hp()}) && run.skipReward(),
            "could not set up camp adventure");
  }
}

void verifyCampAndSaves() {
  AdventureRun run(Hero::Guard, Difficulty::Nightmare);
  AdventureSession session(run.hero(), run.difficulty());
  require(!run.upgradeAtCamp(0), "camp upgrade was offered early");
  prepareCamp(run, session);
  require(run.canUpgradeAtCamp() && !run.upgradeAtCamp(100) && run.canResupply() &&
              run.upgradeAtCamp(1) && run.upgradedDeckIndex() == 1 &&
              !run.upgradeAtCamp(1) && !run.upgradeAtCamp(3) &&
              !run.takeCampCard() && !run.restAtCamp(),
          "upgrade consumed an invalid attempt or allowed a second camp action");

  const std::filesystem::path path = "CardUpgradeIntegrationTest.save";
  const auto snapshot = captureMap(run);
  require(snapshot && snapshot->upgradedDeckIndex == 1 &&
              saveMap(path, *snapshot) == FileStatus::Ok,
          "map record lost upgrade state");
  const auto map = loadMap(path);
  require(map.snapshot && map.snapshot->upgradedDeckIndex == 1,
          "reloaded map lost the upgrade slot");
  require(saveCheckpoint(path, run, session) == FileStatus::Ok,
          "upgraded checkpoint could not be written");
  const auto restored = loadCheckpoint(path);
  require(restored.run && restored.session && restored.run->upgradedDeckIndex() == 1 &&
              !restored.run->canResupply() &&
              restored.session->history().battles.size() == 2,
          "reloaded checkpoint lost its upgrade, camp use, or statistics");

  auto& continued = *restored.run;
  for (int attempt = 0; attempt < 2; ++attempt) {
    require(continued.startBattle(Encounter::Boss), "boss unavailable after restore");
    Combat boss({continued.hero(), continued.difficulty(), Encounter::Boss,
                 continued.hp(), continued.maxHp(), continued.wins(),
                 static_cast<unsigned>(continued.battleDeck().size()),
                 continued.battleDeck(), false, continued.upgradedDeckIndex()}, 17 + attempt);
    require(std::count_if(boss.hand.begin(), boss.hand.end(), [](const HandCard& card) {
              return card.card == Card::RaiseShield && card.upgraded;
            }) == 1 && continued.retreat(Encounter::Boss),
            "upgrade did not transfer to a later boss battle");
  }

  require(writeRecord(path, "DeckBuilderCheckpoint", "0 1 34 0 0 0 0\n") ==
                FileStatus::Ok,
          "could not write a version 1 fixture");
  const auto legacy = loadCheckpoint(path);
  require(legacy.run && legacy.session && !legacy.run->upgradedDeckIndex(),
          "legacy checkpoint should load without an upgrade");
  require(writeRecord(path, "DeckBuilderCheckpoint", "0 1 34 0 0 0 0 10\n",
                      MapSaveVersion) == FileStatus::Ok &&
              loadCheckpoint(path).status == FileStatus::Corrupt,
          "invalid saved camp slot was accepted");
  std::filesystem::remove(path);

  AdventureRun hell(Hero::Guard, Difficulty::Hell);
  AdventureSession hellSession(hell.hero(), hell.difficulty());
  prepareCamp(hell, hellSession);
  require(!hell.canUpgradeAtCamp() && !hell.upgradeAtCamp(0) && hell.takeCampCard(),
          "Hell camp options changed");
}
}  // namespace

int main() {
  try {
    verifyBattleValues();
    verifyReshuffle();
    verifyCampAndSaves();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
