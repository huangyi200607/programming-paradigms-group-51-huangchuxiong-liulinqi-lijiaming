#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "AdventureRun.h"
#include "SoloCombat.h"

using namespace deckbuilder;
using namespace deckbuilder::solo;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void checkInvalidPlays() {
  Combat combat({Hero::Guard, Difficulty::Standard, Encounter::Elite,
                 34, 34, 0, 2, {Card::Slash, Card::RaiseShield}, true}, 1);
  combat.units[1].hp = 0;
  const auto before = combat.signature();
  require(!combat.play(2, 0) && !combat.play(0, -2) &&
              !combat.play(0, -1) && !combat.play(0, 1) &&
              !combat.play(0, 2) && !combat.play(1, 0),
          "an invalid index or target was accepted");
  require(combat.signature() == before, "invalid play changed combat");
  combat.energy = 0;
  require(!combat.play(0, 0), "attack was accepted at zero energy");
  require(combat.startEnemyPhase().has_value() && !combat.play(1, -1) &&
              !combat.startEnemyPhase(),
          "enemy phase allowed a player action or a second start");
}

void checkReshuffle() {
  const std::vector<Card> deck{Card::Slash, Card::RaiseShield, Card::ShieldBash,
                               Card::WarCry, Card::Slash};
  const Input input{Hero::Guard, Difficulty::Standard, Encounter::Normal,
                    34, 34, 0, 4, deck};
  Combat combat(input, 135);
  Combat repeated(input, 135);
  require(combat.draw.size() == 1 && combat.hand.size() >= 4,
          "unexpected opening deck distribution");
  for (int turn = 0; turn < 2; ++turn) {
    require(combat.endTurn() && repeated.endTurn(), "could not advance turn");
    require(combat.energy == combat.maxEnergy &&
                combat.signature() == repeated.signature(),
            "reshuffle did not reproduce with the same seed or restore energy");
    auto cards = combat.draw;
    cards.insert(cards.end(), combat.discard.begin(), combat.discard.end());
    for (const auto& hand : combat.hand)
      if (!ContentCatalog::isUltimate(hand.card)) cards.push_back(hand.card);
    require(std::is_permutation(cards.begin(), cards.end(), deck.begin(), deck.end()),
            "reshuffle duplicated or lost normal cards");
  }
}

void checkForecastAfterPoison() {
  Combat combat({Hero::Alchemist, Difficulty::Standard, Encounter::Normal,
                 32, 32, 0, 1, {Card::ToxicMist}, true}, 1);
  combat.units[0].hp = combat.units[0].maxHp / 2 + 1;
  combat.units[0].shield = 6;
  require(combat.intent(0, true).type == IntentType::Attack,
          "normal enemy started enraged above half health");
  const auto play = combat.play(0, 0);
  require(play && play->poison >= 1 && combat.intent(0).type == IntentType::Attack &&
              combat.intent(0, true).type == IntentType::HeavyAttack,
          "poison did not change the forecast across the rage threshold");
  require(combat.startEnemyPhase().has_value(), "enemy phase failed");
  const auto tick = combat.tickEnemyPoison(0);
  require(tick.damage > 0 && combat.units[0].shield == 6 &&
              combat.act(0).intent.type == IntentType::HeavyAttack,
          "poison forecast disagreed with actual enemy action");
}
}  // namespace

int main() {
  try {
    checkInvalidPlays();
    checkReshuffle();
    checkForecastAfterPoison();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
