#include "CardUpgrade.h"

namespace deckbuilder::expansion {
bool canUpgrade(const CardInstance& instance) {
  return !instance.upgraded && cardInfo(instance.card).name[0] != '\0' &&
         !ContentCatalog::isUltimate(instance.card);
}

bool tryUpgrade(CardInstance& instance) {
  if (!canUpgrade(instance)) return false;
  instance.upgraded = true;
  return true;
}

std::string displayName(const CardInstance& instance) {
  return std::string(cardInfo(instance.card).name) + (instance.upgraded ? "+" : "");
}

CardUpgradeValues upgradeValues(const CardInstance& instance) {
  CardUpgradeValues result{cardInfo(instance.card),
                           instance.card == Card::WarCry ? 1 : 0, 0, 0};
  if (!instance.upgraded) return result;

  switch (instance.card) {
    case Card::Slash:
    case Card::ArmorBreak:
    case Card::BloodSiphon:
      result.info.damage += 2;
      break;
    case Card::TwinSlash:
      ++result.info.damage;
      break;
    case Card::RaiseShield:
    case Card::SmokeScreen:
    case Card::FumeWard:
      result.info.shield += 2;
      break;
    case Card::VenomBlade:
    case Card::ToxicMist:
    case Card::PainFlare:
      ++result.info.poison;
      break;
    case Card::EmergencyHeal:
    case Card::DistillRemedy:
      result.info.heal += 2;
      break;
    case Card::ShieldBash:
      result.shieldRatioBonus = 20;
      break;
    case Card::WarCry:
      ++result.drawCount;
      break;
    case Card::Catalyst:
    case Card::Burst:
      result.energyDiscountHalfUnits = 1;
      break;
    case Card::LegionKing:
    case Card::Biohazard:
      break;
  }
  return result;
}
}  // namespace deckbuilder::expansion
