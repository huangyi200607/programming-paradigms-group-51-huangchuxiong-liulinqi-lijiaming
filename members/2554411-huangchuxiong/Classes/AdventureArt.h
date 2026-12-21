#ifndef DECKBUILDER_CLASSES_ADVENTURE_ART_H_
#define DECKBUILDER_CLASSES_ADVENTURE_ART_H_

#include <iterator>
#include <string>
#include <string_view>

#include "BattleMotion.h"
#include "ContentCatalog.h"

namespace deckbuilder::art {
inline constexpr char Observatory[] = "backgrounds/observatory_title.png";
inline constexpr char MainMenu[] = "backgrounds/main_menu_bg.png";
inline constexpr char Route[] = "backgrounds/map_bg.png";
inline constexpr char Battle[] = "backgrounds/battle_bg.png";
inline constexpr char BossBattle[] = "backgrounds/boss_battle_bg.png";
inline constexpr char Reward[] = "backgrounds/reward_bg.png";
inline constexpr char Goblin[] = "enemies/enemy_goblin.png";
inline constexpr char Skeleton[] = "enemies/enemy_skeleton.png";
inline constexpr char Boss[] = "enemies/enemy_boss.png";
inline constexpr char Health[] = "ui/icon_health.png";
inline constexpr char Energy[] = "ui/icon_energy.png";
inline constexpr char Shield[] = "ui/icon_shield.png";
inline constexpr char Poison[] = "ui/icon_poison.png";
inline constexpr char Attack[] = "ui/icon_attack.png";
inline constexpr char HeavyAttack[] = "ui/icon_heavy_attack.png";
inline constexpr char Defend[] = "ui/icon_defend.png";
inline constexpr char Weaken[] = "ui/icon_weaken.png";
inline constexpr char Vulnerable[] = "ui/icon_vulnerable.png";
inline constexpr char HammerCharge[] = "ui/icon_hammer_charge.png";
inline constexpr char HammerSlam[] = "ui/icon_hammer_slam.png";
inline constexpr char Turn[] = "ui/icon_turn.png";
inline constexpr char StrengthBadge[] = "relics/relic_strength_badge.png";
inline constexpr char PoisonCore[] = "relics/relic_poison_core.png";
inline constexpr char GuardianRing[] = "relics/relic_guardian_ring.png";
inline constexpr char GuideNarrator[] = "ui/guide_narrator.png";

inline const char* expressionStrip(Hero hero) {
  return hero == Hero::Guard
             ? "characters/hero_warrior_expression_strip.png"
             : "characters/hero_poisonmage_expression_strip.png";
}

inline const char* heroFull(Hero hero) {
  return hero == Hero::Guard ? "characters/hero_warrior_full.png"
                             : "characters/hero_poisonmage_full.png";
}

inline const char* heroAvatar(Hero hero) {
  return hero == Hero::Guard ? "characters/hero_warrior_avatar.png"
                             : "characters/hero_poisonmage_avatar.png";
}

inline const char* relicIcon(Relic relic) {
  switch (relic) {
    case Relic::StrengthBadge:
      return StrengthBadge;
    case Relic::PoisonCore:
      return PoisonCore;
    case Relic::GuardianRing:
      return GuardianRing;
  }
  return Shield;
}

inline const FaceAtlas& heroFace(Hero hero) {
  static const FaceAtlas guard{"characters/hero_warrior_faces.png",
                               {{526, 111}, {43, 25}, {129, 70}},
                               {{540, 162}, {25, 17}, {78, 64}},
                               {{{{424, 241}, {437, 406}},
                                 {{423, 238}, {427, 402}},
                                 {{423, 237}, {439, 410}},
                                 {{426, 241}, {438, 416}}}}};
  static const FaceAtlas alchemist{"characters/hero_poisonmage_faces.png",
                                   {{552, 134}, {46, 25}, {137, 74}},
                                   {{560, 185}, {31, 21}, {95, 82}},
                                   {{{{428, 228}, {412, 400}},
                                     {{429, 230}, {409, 406}},
                                     {{428, 230}, {418, 406}},
                                     {{430, 232}, {420, 411}}}}};
  return hero == Hero::Guard ? guard : alchemist;
}

inline const FaceAtlas& enemyFace(std::string_view path) {
  static const FaceAtlas goblin{"enemies/enemy_goblin_faces.png",
                                {{352, 199}, {37, 30}, {100, 75}},
                                {{324, 279}, {36, 32}, {102, 112}},
                                {{{{255, 238}, {224, 407}},
                                  {{256, 240}, {226, 400}},
                                  {{257, 241}, {216, 384}},
                                  {{258, 243}, {224, 432}}}}};
  static const FaceAtlas skeleton{"enemies/enemy_skeleton_faces.png",
                                  {{470, 127}, {35, 24}, {130, 83}},
                                  {{485, 165}, {34, 27}, {120, 112}},
                                  {{{{222, 253}, {257, 421}},
                                    {{226, 250}, {259, 407}},
                                    {{223, 253}, {250, 408}},
                                    {{224, 251}, {270, 433}}}}};
  static const FaceAtlas boss{"enemies/enemy_boss_faces.png",
                              {{573, 154}, {35, 33}, {136, 135}},
                              {{0, 0}, {0, 0}, {0, 0}},
                              {{{{263, 310}, {}},
                                {{264, 313}, {}},
                                {{266, 311}, {}},
                                {{265, 309}, {}}}}};
  if (path == Skeleton) return skeleton;
  if (path == Boss) return boss;
  return goblin;
}

inline std::string expressionPath(std::string_view default_path,
                                  ActorSprite::Expression expression) {
  using Expression = ActorSprite::Expression;
  // Keep the default art's canvas and foot position in each optional PNG.
  constexpr std::string_view kSuffixes[] = {
      "idle", "attack", "hurt", "guard", "low_hp", "victory", "defeat"};
  static_assert(std::size(kSuffixes) == ActorSprite::kExpressionCount);
  const std::size_t index = static_cast<std::size_t>(expression);
  if (index >= std::size(kSuffixes) || default_path.empty()) return {};
  std::string path(default_path.substr(0, default_path.rfind('.')));
  if (path.size() >= 5 && path.compare(path.size() - 5, 5, "_full") == 0) {
    path.erase(path.size() - 5);
  }
  path.append("_").append(kSuffixes[index]).append(".png");
  return path;
}

inline std::string heroExpression(Hero hero,
                                  ActorSprite::Expression expression) {
  return expressionPath(heroFull(hero), expression);
}

inline std::string enemyExpression(std::string_view artwork,
                                   ActorSprite::Expression expression) {
  return expressionPath(artwork, expression);
}

inline const char* cardImage(Card card, Hero /*hero*/) {
  switch (card) {
    case Card::FumeWard:
      return "cards/card_poison_fume_ward.png";
    case Card::DistillRemedy:
      return "cards/card_poison_distill_remedy.png";
    case Card::Slash:
      return "cards/card_warrior_strike.png";
    case Card::RaiseShield:
      return "cards/card_warrior_defend.png";
    case Card::VenomBlade:
      return "cards/card_poison_dagger.png";
    case Card::SmokeScreen:
      return "cards/card_poison_defend.png";
    case Card::ToxicMist:
      return "cards/card_poison_cloud.png";
    case Card::Burst:
      return "cards/card_poison_explosion.png";
    case Card::ArmorBreak:
      return "cards/card_warrior_heavy_attack.png";
    case Card::Catalyst:
      return "cards/card_poison_bottle.png";
    case Card::ShieldBash:
      return "cards/card_warrior_shield_bash.png";
    case Card::WarCry:
      return "cards/card_warrior_inspire.png";
    case Card::TwinSlash:
      return "cards/card_warrior_twin_slash.png";
    case Card::PainFlare:
      return "cards/card_poison_pain_flare.png";
    case Card::BloodSiphon:
      return "cards/card_shared_blood_siphon.png";
    case Card::EmergencyHeal:
      return "cards/card_shared_emergency_heal.png";
    case Card::LegionKing:
      return "cards/card_warrior_legion_king.png";
    case Card::Biohazard:
      return "cards/card_poison_biohazard.png";
  }
  return nullptr;
}

inline const char* cardFallback(Card card, Hero hero) {
  switch (card) {
    case Card::FumeWard:
      return cardImage(Card::SmokeScreen, hero);
    case Card::DistillRemedy:
      return cardImage(Card::Catalyst, hero);
    case Card::TwinSlash:
      return cardImage(Card::ArmorBreak, hero);
    case Card::PainFlare:
      return cardImage(Card::ToxicMist, hero);
    case Card::BloodSiphon:
      return cardImage(Card::VenomBlade, hero);
    case Card::EmergencyHeal:
      return cardImage(Card::WarCry, hero);
    case Card::LegionKing:
      return cardImage(Card::ShieldBash, hero);
    case Card::Biohazard:
      return cardImage(Card::Burst, hero);
    default:
      return cardImage(card, hero);
  }
}

inline const char* routeIcon(Encounter encounter) {
  switch (encounter) {
    case Encounter::Normal:
      return Attack;
    case Encounter::Elite:
      return Defend;
    case Encounter::Infection:
      return Poison;
    case Encounter::Boss:
      return Shield;
  }
  return nullptr;
}
}  // namespace deckbuilder::art

#endif  // DECKBUILDER_CLASSES_ADVENTURE_ART_H_
