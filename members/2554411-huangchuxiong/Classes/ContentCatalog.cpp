#include "ContentCatalog.h"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace deckbuilder {
namespace ContentCatalog {
const HeroInfo& hero(Hero id) {
  static const HeroInfo guard{
      "守护骑士",
      34,
      "坚壁防御：下回合最多保留 12 盾",
      "守护徽章",
      "开战获得 1 到 3 点护盾",
      {Card::Slash, Card::RaiseShield, Card::ShieldBash, Card::RaiseShield,
       Card::Slash, Card::WarCry, Card::RaiseShield}};
  static const HeroInfo alchemist{
      "绝命毒师",
      32,
      "雾纱护盾应付重击，剩余护盾换回合清零",
      "淬毒吊坠",
      "每回合首次让敌人中毒、虚弱或易伤时，获得 2 点护盾。",
      {Card::ToxicMist, Card::SmokeScreen, Card::VenomBlade, Card::Burst,
       Card::FumeWard, Card::VenomBlade, Card::DistillRemedy}};
  return id == Hero::Guard ? guard : alchemist;
}

int maxEnergy(int wins) { return 3 + std::clamp(wins, 0, 2); }

std::vector<Relic> equippedRelics(Hero id, int wins) {
  const bool guard = id == Hero::Guard;
  std::vector<Relic> result{guard ? Relic::StrengthBadge : Relic::PoisonCore};
  if (wins >= 1) result.push_back(Relic::GuardianRing);
  if (wins >= 2)
    result.push_back(guard ? Relic::PoisonCore : Relic::StrengthBadge);
  return result;
}

RelicInfo relicInfo(Relic relic, Difficulty level) {
  switch (relic) {
    case Relic::StrengthBadge:
      return {hero(Hero::Guard).relic,
              "每场战斗开始时，获得 " +
                  std::to_string(difficulty(level).badgeShield) + " 点护盾。",
              "开战时触发"};
    case Relic::PoisonCore:
      return {hero(Hero::Alchemist).relic,
              hero(Hero::Alchemist).relicDescription, "每回合触发一次"};
    case Relic::GuardianRing:
      return {"守护指环",
              "回合结束时，若本回合打出至少 3 "
              "张牌，\n或有敌人处于中毒或易伤状态，获得 3 点护盾。",
              "回合结束时触发"};
  }
  return {};
}

const char* encounterName(Encounter id) {
  switch (id) {
    case Encounter::Normal:
      return "1. 普通战";
    case Encounter::Elite:
      return "2A. 精英双敌";
    case Encounter::Infection:
      return "2B. 毒雾遭遇";
    case Encounter::Boss:
      return "3. 诅咒守卫战";
  }
  return "";
}

const std::vector<Card>& heroCards(Hero id) {
  static const std::vector<Card> guard{
      Card::Slash,       Card::RaiseShield,   Card::ArmorBreak,
      Card::ShieldBash,  Card::WarCry,        Card::TwinSlash,
      Card::BloodSiphon, Card::EmergencyHeal, Card::LegionKing};
  static const std::vector<Card> alchemist{
      Card::VenomBlade,    Card::SmokeScreen,   Card::ToxicMist,
      Card::Catalyst,      Card::Burst,         Card::PainFlare,
      Card::FumeWard,      Card::DistillRemedy, Card::BloodSiphon,
      Card::EmergencyHeal, Card::Biohazard};
  return id == Hero::Guard ? guard : alchemist;
}

bool isLimitedHeal(Card card) {
  return card == Card::EmergencyHeal || card == Card::DistillRemedy;
}

bool isHealingCard(Card card) {
  return card == Card::BloodSiphon || isLimitedHeal(card);
}
bool isUltimate(Card card) {
  return card == Card::LegionKing || card == Card::Biohazard;
}

std::array<Card, 3> rewardCards(Hero id, Encounter encounter, Difficulty) {
  if (id == Hero::Guard) {
    if (encounter == Encounter::Elite)
      return {Card::ShieldBash, Card::TwinSlash, Card::EmergencyHeal};
    if (encounter == Encounter::Infection)
      return {Card::ArmorBreak, Card::TwinSlash, Card::EmergencyHeal};
    return {Card::ArmorBreak, Card::TwinSlash, Card::BloodSiphon};
  }
  if (encounter == Encounter::Elite)
    return {Card::Burst, Card::PainFlare, Card::EmergencyHeal};
  if (encounter == Encounter::Infection)
    return {Card::Catalyst, Card::Burst, Card::EmergencyHeal};
  return {Card::Catalyst, Card::PainFlare, Card::BloodSiphon};
}

const DifficultyInfo& difficulty(Difficulty id) {
  static constexpr DifficultyInfo novice{
      "简单", "打赢后回满生命。", 8, 80, 75, 16, 3, 1, true, 60, 25, 1000};
  static constexpr DifficultyInfo standard{
      "正常", "战后回满生命，重击前要做好准备。",
      0,      100,
      100,    11,
      2,      1,
      true,   40,
      35,     800};
  static constexpr DifficultyInfo nightmare{
      "困难", "伤口会带到下一场，营地仍能休整。",
      -2,     115,
      115,    8,
      1,      2,
      false,  25,
      35,     500};
  static constexpr DifficultyInfo hell{
      "地狱", "伤口会带到下一场，营地只提供补给牌。",
      -3,     138,
      136,    0,
      1,      2,
      false,  15,
      25,     300};
  switch (id) {
    case Difficulty::Novice:
      return novice;
    case Difficulty::Nightmare:
      return nightmare;
    case Difficulty::Hell:
      return hell;
    case Difficulty::Standard:
      return standard;
  }
  return standard;
}

namespace {
int scaled(int amount, int percent) { return (amount * percent + 50) / 100; }
}  // namespace

int heroMaxHp(Hero id, Difficulty level) {
  return hero(id).maxHp + difficulty(level).heroHpOffset;
}

int enemyMaxHp(Encounter encounter, unsigned enemy, Difficulty level) {
  int base = 0;
  switch (encounter) {
    case Encounter::Normal:
      base = 36;
      break;
    case Encounter::Elite:
      base = enemy == 0 ? 40 : 22;
      break;
    case Encounter::Infection:
      base = 44;
      break;
    case Encounter::Boss:
      base = 78;
      break;
  }
  return scaled(base, difficulty(level).enemyHpPercent);
}

EnemyIntent enemyIntent(Encounter encounter, unsigned enemy, Difficulty level,
                        int round, int hp, int maxHp, bool rageUsed,
                        bool charged) {
  using Type = IntentType;
  constexpr int kSlam = 19;
  constexpr int kEnragedSlam = 23;
  constexpr std::array<EnemyIntent, 4> goblin{{{Type::Attack, 11},
                                               {Type::Defend, 9},
                                               {Type::HeavyAttack, 17},
                                               {Type::Weaken, 1}}};
  constexpr std::array<EnemyIntent, 4> sentinel{{{Type::HeavyAttack, 15},
                                                 {Type::Defend, 12},
                                                 {Type::Weaken, 1},
                                                 {Type::Attack, 9}}};
  constexpr std::array<EnemyIntent, 3> caster{
      {{Type::Weaken, 1}, {Type::Attack, 6}, {Type::Vulnerable, 1}}};
  constexpr std::array<EnemyIntent, 4> spore{{{Type::Attack, 10},
                                              {Type::Vulnerable, 1},
                                              {Type::HeavyAttack, 17},
                                              {Type::Defend, 9}}};
  constexpr std::array<EnemyIntent, 5> boss{{{Type::Attack, 12},
                                             {Type::Charge, kSlam},
                                             {Type::Attack, 12},
                                             {Type::Defend, 13},
                                             {Type::Weaken, 1}}};
  constexpr std::array<EnemyIntent, 3> frenzy{{{Type::Charge, kEnragedSlam},
                                               {Type::Weaken, 1},
                                               {Type::HeavyAttack, 17}}};
  const auto& tuning = difficulty(level);
  const bool half = hp > 0 && hp * 2 <= maxHp;
  if (encounter == Encounter::Normal && half && !rageUsed) {
    return {Type::HeavyAttack, scaled(19, tuning.enemyActionPercent), true};
  }

  const auto turn = static_cast<unsigned>(std::max(1, round) - 1);
  EnemyIntent intent{Type::Attack, 0};
  switch (encounter) {
    case Encounter::Normal:
      intent = goblin[turn % goblin.size()];
      break;
    case Encounter::Elite:
      intent = enemy == 0 ? sentinel[turn % sentinel.size()]
                          : caster[turn % caster.size()];
      break;
    case Encounter::Infection:
      intent = spore[turn % spore.size()];
      break;
    case Encounter::Boss:
      if (charged)
        intent = {Type::Slam, half ? kEnragedSlam : kSlam, half};
      else if (half)
        intent = frenzy[turn % frenzy.size()];
      else
        intent = boss[turn % boss.size()];
      break;
  }
  if (intent.type == Type::Weaken) {
    intent.amount = tuning.weakTurns;
  } else if (intent.type == Type::Charge || intent.type == Type::Slam) {
    intent.amount = intent.amount * tuning.enemyActionPercent / 100;
    if (level == Difficulty::Hell) {
      // The charged hit must leave a fully healthy hero standing.
      const int min_hp = std::min(heroMaxHp(Hero::Guard, level),
                                  heroMaxHp(Hero::Alchemist, level));
      intent.amount = std::min(intent.amount, min_hp - 1);
    }
  } else if (intent.type != Type::Vulnerable) {
    intent.amount = scaled(intent.amount, intent.type == Type::Defend
                                              ? tuning.enemyHpPercent
                                              : tuning.enemyActionPercent);
  }
  return intent;
}

bool isAttack(IntentType type) {
  return type == IntentType::Attack || type == IntentType::HeavyAttack ||
         type == IntentType::Slam;
}

int modifiedDamage(int amount, bool weak, bool vulnerable) {
  const auto reduced = weak ? static_cast<long long>(amount) * 3 / 4 : amount;
  const auto adjusted = vulnerable ? reduced + reduced / 2 : reduced;
  return static_cast<int>(std::min(
      adjusted, static_cast<long long>(std::numeric_limits<int>::max())));
}

int shieldBashDamage(int shield, int percent, bool weak, bool vulnerable,
                     bool boosted) {
  const auto scaled = (static_cast<long long>(shield) * percent + 50) / 100;
  const auto base = static_cast<int>(std::clamp(
      scaled, 2LL, static_cast<long long>(std::numeric_limits<int>::max())));
  const int buffed = modifiedDamage(base, weak, boosted);
  return std::clamp(modifiedDamage(buffed, false, vulnerable), 2, 20);
}

int cardDamage(Card card, int shield, int poison, bool weak, bool vulnerable) {
  if (card == Card::Burst) {
    const auto damage =
        std::min(4 + static_cast<long long>(poison) * 2,
                 static_cast<long long>(std::numeric_limits<int>::max()));
    return modifiedDamage(static_cast<int>(damage), false, vulnerable);
  }
  if (card == Card::ShieldBash)
    return shieldBashDamage(shield, 100, weak, vulnerable);
  return modifiedDamage(cardInfo(card).damage, weak, vulnerable);
}

int catalystPoison(int poison) {
  return poison + std::min(poison, std::numeric_limits<int>::max() - poison);
}

int nextRoundShield(Hero hero, int remainingShield) {
  return hero == Hero::Guard ? std::min(remainingShield, ShieldCarryLimit) : 0;
}
}  // namespace ContentCatalog

const CardInfo& cardInfo(Card card) {
  static constexpr std::array<CardInfo, 18> cards{
      {{"挥砍", "造成 6 点伤害", 1, true, CardKind::Attack, 6},
       {"举盾", "获得 6 护盾", 1, false, CardKind::Guard, 0, 6},
       {"破甲重击", "造成 10 点伤害\n施加 2 回合易伤", 2, true,
        CardKind::Attack, 10, 0, 0, 0, 2},
       {"盾击", "按护盾值造成伤害\n不耗盾，伤害 2–20", 1, true,
        CardKind::Attack},
       {"战吼坚守", "获得 4 护盾\n抽 1 张牌", 1, false, CardKind::Tactic, 0, 4},
       {"毒刃", "造成 4 点伤害\n施加 2 层中毒", 1, true, CardKind::Poison, 4, 0,
        2},
       {"烟幕", "获得 5 护盾\n使敌人虚弱 1 回合", 1, true, CardKind::Guard, 0,
        5, 0, 1},
       {"剧毒迷雾", "施加 4 层中毒\n中毒绕过护盾", 1, true, CardKind::Poison, 0,
        0, 4},
       {"催化药剂", "使中毒层数翻倍\n未中毒则施加 2 层", 1, true,
        CardKind::Poison},
       {"毒爆", "4 + 中毒层数×2\n穿盾，清除中毒", 2, true, CardKind::Poison},
       {"破军连斩", "连续攻击两次，每次 5 点伤害", 2, true, CardKind::Attack, 5,
        0, 0, 0, 0, 0, 2},
       {"痛苦毒发", "施加 3 层中毒\n立刻结算，不减层", 2, true,
        CardKind::Poison, 0, 0, 3},
       {"嗜血汲取", "穿盾造成 7 点伤害\n回复 4 生命，消耗", 2, true,
        CardKind::Attack, 7, 0, 0, 0, 0, 4},
       {"应急圣愈", "回复 6 生命，获得 3 盾\n本战最多两次", 2, false,
        CardKind::Guard, 0, 3, 0, 0, 0, 6},
       {"军团之王", "本场攻击提高 50%\n出牌时获得 1 护盾", 3, false,
        CardKind::Tactic},
       {"生化危机", "本场中毒伤害翻倍\n仅影响敌人", 3, false, CardKind::Poison},
       {"雾纱护盾", "获得 6 护盾", 1, false, CardKind::Guard, 0, 6},
       {"回生药剂", "回复 4 生命，获得 2 盾\n与圣愈共用次数", 1, false,
        CardKind::Guard, 0, 2, 0, 0, 0, 4}}};
  static constexpr CardInfo invalid{"", "", 0, false, CardKind::Attack};
  const auto index = static_cast<std::size_t>(card);
  return index < cards.size() ? cards[index] : invalid;
}
}  // namespace deckbuilder
