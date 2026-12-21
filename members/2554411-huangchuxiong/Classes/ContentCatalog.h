#ifndef DECKBUILDER_CLASSES_CONTENT_CATALOG_H_
#define DECKBUILDER_CLASSES_CONTENT_CATALOG_H_

#include <array>
#include <string>
#include <vector>

namespace deckbuilder {
enum class Hero { Guard, Alchemist };
enum class Relic { StrengthBadge, PoisonCore, GuardianRing };
struct RelicInfo {
  const char* name;
  std::string effect;
  const char* timing;
};

enum class Card {
  Slash,
  RaiseShield,
  ArmorBreak,
  ShieldBash,
  WarCry,
  VenomBlade,
  SmokeScreen,
  ToxicMist,
  Catalyst,
  Burst,
  TwinSlash,
  PainFlare,
  BloodSiphon,
  EmergencyHeal,
  LegionKing,
  Biohazard,
  FumeWard,
  DistillRemedy
};
enum class Encounter { Normal, Elite, Infection, Boss };
enum class CardKind { Attack, Guard, Poison, Tactic };
enum class Difficulty { Novice, Standard, Nightmare, Hell };
enum class IntentType {
  Attack,
  HeavyAttack,
  Defend,
  Vulnerable,
  Weaken,
  Charge,
  Slam
};

struct DifficultyInfo {
  const char* name;
  const char* description;
  int heroHpOffset;
  int enemyHpPercent;
  int enemyActionPercent;
  int campHeal;
  int badgeShield;
  int weakTurns;
  bool healsAfterVictory;
  int upperOdds;
  int middleOdds;
  int ultimateOddsPerTenThousand;
};

struct EnemyIntent {
  IntentType type;
  int amount;
  bool enraged = false;
};

struct HeroInfo {
  const char* name;
  int maxHp;
  const char* mechanism;
  const char* relic;
  const char* relicDescription;
  std::array<Card, 7> startingDeck;
};

struct CardInfo {
  const char* name;
  const char* description;
  int cost;
  bool targetsEnemy;
  CardKind kind;
  int damage = 0;
  int shield = 0;
  int poison = 0;
  int weak = 0;
  int vulnerable = 0;
  int heal = 0;
  int hits = 1;
};

namespace ContentCatalog {
const HeroInfo& hero(Hero id);
int maxEnergy(int wins);
std::vector<Relic> equippedRelics(Hero hero, int wins);
RelicInfo relicInfo(Relic relic, Difficulty level);
const char* encounterName(Encounter id);
const std::vector<Card>& heroCards(Hero hero);
std::array<Card, 3> rewardCards(Hero hero, Encounter encounter,
                                Difficulty difficulty);
bool isLimitedHeal(Card card);
bool isHealingCard(Card card);
bool isUltimate(Card card);
const DifficultyInfo& difficulty(Difficulty id);
int heroMaxHp(Hero hero, Difficulty difficulty);
int enemyMaxHp(Encounter encounter, unsigned enemy, Difficulty difficulty);
EnemyIntent enemyIntent(Encounter encounter, unsigned enemy,
                        Difficulty difficulty, int round, int hp, int maxHp,
                        bool rageUsed, bool charged = false);
bool isAttack(IntentType type);
int modifiedDamage(int amount, bool weak, bool vulnerable);
int shieldBashDamage(int shield, int percent, bool weak = false,
                     bool vulnerable = false, bool boosted = false);
int cardDamage(Card card, int shield, int poison, bool weak,
               bool vulnerable = false);
int catalystPoison(int poison);
int nextRoundShield(Hero hero, int remainingShield);
inline constexpr int ShieldCarryLimit = 12;
}  // namespace ContentCatalog

const CardInfo& cardInfo(Card card);
}  // namespace deckbuilder

#endif  // DECKBUILDER_CLASSES_CONTENT_CATALOG_H_
