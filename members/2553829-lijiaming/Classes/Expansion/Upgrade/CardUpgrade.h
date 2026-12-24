#pragma once

#include <string>

#include "ContentCatalog.h"

namespace deckbuilder::expansion {
struct CardInstance {
  Card card;
  bool upgraded = false;

  constexpr CardInstance(Card type, bool isUpgraded = false)
      : card(type), upgraded(isUpgraded) {}

  constexpr bool operator==(const CardInstance& other) const {
    return card == other.card && upgraded == other.upgraded;
  }
  constexpr bool operator==(Card type) const { return card == type; }
  friend constexpr bool operator==(Card type, const CardInstance& instance) {
    return instance == type;
  }
};

struct CardUpgradeValues {
  CardInfo info;
  int drawCount;
  int shieldRatioBonus;
  int energyDiscountHalfUnits;
};

bool canUpgrade(const CardInstance& instance);
bool tryUpgrade(CardInstance& instance);
std::string displayName(const CardInstance& instance);
CardUpgradeValues upgradeValues(const CardInstance& instance);
}  // namespace deckbuilder::expansion
