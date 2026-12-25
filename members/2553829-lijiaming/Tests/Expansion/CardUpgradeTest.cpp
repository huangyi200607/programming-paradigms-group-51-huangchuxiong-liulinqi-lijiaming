#include <iostream>
#include <stdexcept>

#include "Expansion/Upgrade/CardUpgrade.h"

using namespace deckbuilder;
using namespace deckbuilder::expansion;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

CardUpgradeValues upgradedValues(Card card) {
  CardInstance instance(card);
  require(tryUpgrade(instance), "eligible card was not upgraded");
  return upgradeValues(instance);
}

void baselineMatchesCatalog() {
  for (Hero hero : {Hero::Guard, Hero::Alchemist}) {
    for (Card card : ContentCatalog::heroCards(hero)) {
      const auto& base = cardInfo(card);
      const CardInstance instance(card);
      const auto value = upgradeValues(instance);
      const auto& info = value.info;
      require(info.cost == base.cost && info.damage == base.damage &&
                  info.shield == base.shield && info.poison == base.poison &&
                  info.heal == base.heal && info.weak == base.weak &&
                  info.vulnerable == base.vulnerable &&
                  info.targetsEnemy == base.targetsEnemy && info.hits == base.hits &&
                  info.kind == base.kind && value.energyDiscountHalfUnits == 0 &&
                  value.shieldRatioBonus == 0 &&
                  value.drawCount == (card == Card::WarCry ? 1 : 0) &&
                  displayName(instance) == base.name,
              "unupgraded definition diverged from the catalog");
      if (ContentCatalog::isUltimate(card)) continue;
      const auto upgraded = upgradedValues(card);
      require(upgraded.info.damage > base.damage || upgraded.info.shield > base.shield ||
                  upgraded.info.poison > base.poison || upgraded.info.heal > base.heal ||
                  upgraded.drawCount > value.drawCount || upgraded.shieldRatioBonus > 0 ||
                  upgraded.energyDiscountHalfUnits > 0,
              "a normal card has no upgrade benefit");
    }
  }
}

void verifyUpgrades() {
  CardInstance first(Card::Slash);
  CardInstance second(Card::Slash);
  require(tryUpgrade(first) && !tryUpgrade(first) && !second.upgraded &&
              upgradeValues(first).info.damage == 8 &&
              upgradeValues(second).info.damage == 6 &&
              displayName(first) == std::string(cardInfo(Card::Slash).name) + "+" &&
              displayName(second) == cardInfo(Card::Slash).name,
          "a same-type copy changed or repeat upgrade succeeded");
  require(upgradedValues(Card::RaiseShield).info.shield == 8 &&
              upgradedValues(Card::ToxicMist).info.poison == 5 &&
              upgradedValues(Card::Burst).energyDiscountHalfUnits == 1 &&
              upgradedValues(Card::WarCry).drawCount == 2 &&
              upgradedValues(Card::ShieldBash).shieldRatioBonus == 20 &&
              upgradedValues(Card::DistillRemedy).info.heal == 6,
          "an upgrade did not apply its expected benefit");
  CardInstance king(Card::LegionKing);
  CardInstance hazard(Card::Biohazard);
  CardInstance invalid(static_cast<Card>(-1));
  require(!tryUpgrade(king) && !tryUpgrade(hazard) && !tryUpgrade(invalid),
          "a battle-only or invalid card was upgradeable");
}
}  // namespace

int main() {
  try {
    baselineMatchesCatalog();
    verifyUpgrades();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
