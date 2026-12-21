#include "SoloCombat.h"

#include <algorithm>
#include <limits>
#include <unordered_set>
#include <utility>

namespace deckbuilder::solo {
namespace {
int bounded(long long value) {
  return static_cast<int>(std::clamp(
      value, 0LL, static_cast<long long>(std::numeric_limits<int>::max())));
}

int plus(int value, int increment) {
  return bounded(static_cast<long long>(value) + increment);
}

int powered(int damage, bool active) {
  return active ? bounded(static_cast<long long>(damage) * 2) : damage;
}

int scaleAmount(int base, int percent) {
  return bounded((static_cast<long long>(base) * percent + 50) / 100);
}

int poisonBonusPercent(Fortune fortune) {
  // Keep stacked poison payoffs narrower than standalone card effects.
  return fortune == Fortune::Upper ? 125 : fortune == Fortune::Lower ? 75 : 100;
}

constexpr std::size_t kBeamWidth = 96;
constexpr std::size_t kRetryBeamWidth = 192;
constexpr int kNarrowBeamAttempts = 8;

Hit splitEnemyHit(const Unit& unit, int incoming, bool bypass) {
  const int blocked = bypass ? 0 : std::min(unit.shield, incoming);
  return {std::min(unit.hp, incoming - blocked), blocked};
}

void applyEnemyHit(Unit& unit, const Hit& hit) {
  unit.shield -= hit.blocked;
  unit.hp -= hit.damage;
}

constexpr int kMoveLimit = 125;
constexpr int kRoundLimit = 28;

bool sameOptions(const HandCard& left, const HandCard& right) {
  return left == right;
}
}  // namespace

float cardCost(const HandCard& card) {
  const int base = cardInfo(card.card).cost;
  if (base != 2) return static_cast<float>(base);
  if (card.fortune == Fortune::Lower) return 1.5f;
  if (card.fortune == Fortune::Upper) return 2.5f;
  return 2.0f;
}

std::string energyText(float energy) {
  const int whole = static_cast<int>(energy);
  return std::to_string(whole) + (energy > whole ? ".5" : "");
}

int adjusted(int base, Fortune fortune) {
  const int percent = fortune == Fortune::Upper   ? 125
                      : fortune == Fortune::Lower ? 80
                                                  : 100;
  return scaleAmount(base, percent);
}

int shieldBashPercent(Fortune fortune) {
  return fortune == Fortune::Upper ? 120 : fortune == Fortune::Lower ? 80 : 100;
}

const char* fortuneName(Fortune fortune) {
  switch (fortune) {
    case Fortune::Upper:
      return "传奇";
    case Fortune::Middle:
      return "史诗";
    case Fortune::Lower:
      return "稀有";
    case Fortune::Legendary:
      return "绝世";
  }
  return "";
}

std::string cardText(const HandCard& card) {
  const auto& info = cardInfo(card.card);
  const auto number = [&](int base) {
    return std::to_string(adjusted(base, card.fortune));
  };
  switch (card.card) {
    case Card::Slash:
      return number(info.damage) + " 伤害";
    case Card::FumeWard:
    case Card::RaiseShield:
      return number(info.shield) + " 护盾";
    case Card::ArmorBreak:
      return number(info.damage) + " 伤害\n易伤 2 回合";
    case Card::ShieldBash:
      return "伤害为护盾×" + std::to_string(shieldBashPercent(card.fortune)) +
             "%\n不耗盾，伤害 2–20";
    case Card::WarCry:
      return number(info.shield) + " 护盾，抽 1 张";
    case Card::VenomBlade:
      return number(info.damage) + " 伤害\n施加 " + number(info.poison) +
             " 层中毒";
    case Card::SmokeScreen:
      return number(info.shield) + " 护盾\n敌人虚弱 1 回合";
    case Card::ToxicMist:
      return number(info.poison) + " 层中毒\n中毒绕过护盾";
    case Card::TwinSlash:
      return number(info.damage) + " 伤害 × 2";
    case Card::PainFlare:
      return "施加 " + number(info.poison) + " 层中毒\n立刻结算，不减层";
    case Card::Catalyst: {
      const int bonus = poisonBonusPercent(card.fortune);
      return std::string("毒层约 ×") +
             (bonus == 125  ? "2.25"
              : bonus == 75 ? "1.75"
                            : "2") +
             "\n无毒先上 " + number(2) + " 层";
    }
    case Card::Burst: {
      const int bonus = poisonBonusPercent(card.fortune);
      return number(4) + " + 中毒×" +
             (bonus == 125  ? "2.5"
              : bonus == 75 ? "1.5"
                            : "2") +
             "\n穿盾，清除中毒";
    }
    case Card::BloodSiphon:
      return number(info.damage) + " 伤害（穿盾）\n回复 " + number(info.heal) +
             " 生命";
    case Card::DistillRemedy:
    case Card::EmergencyHeal:
      return "回复 " + number(info.heal) + " 生命\n获得 " +
             number(info.shield) + " 护盾";
    case Card::LegionKing:
    case Card::Biohazard:
      return info.description;
  }
  return {};
}

Combat::Combat(const Input& input, std::uint64_t seed)
    : hero(input.hero),
      difficulty(input.difficulty),
      encounter(input.encounter),
      hp(input.hp),
      maxHp(input.maxHp),
      maxEnergy(ContentCatalog::maxEnergy(input.preview ? 0 : input.wins)),
      energy(static_cast<float>(maxEnergy)),
      draw(input.deck),
      random_(seed),
      hand_size_(input.handSize),
      preview_(input.preview) {
  for (const auto relic : ContentCatalog::equippedRelics(hero, input.wins)) {
    switch (relic) {
      case Relic::StrengthBadge:
        badge = true;
        break;
      case Relic::GuardianRing:
        ring = true;
        break;
      case Relic::PoisonCore:
        core = true;
        break;
    }
  }
  shield = badge ? ContentCatalog::difficulty(difficulty).badgeShield : 0;
  draw.erase(
      std::remove_if(draw.begin(), draw.end(), ContentCatalog::isUltimate),
      draw.end());
  unitCount = encounter == Encounter::Elite ? 2 : 1;
  for (std::size_t i = 0; i < unitCount; ++i) {
    const int amount = ContentCatalog::enemyMaxHp(
        encounter, static_cast<unsigned>(i), difficulty);
    units[i].hp = units[i].maxHp = amount;
  }
  shuffle(draw);
  std::reverse(draw.begin(), draw.end());
  advanceStart();
}

std::uint64_t Combat::nextRandom() {
  std::uint64_t x = (random_ += 0x9e3779b97f4a7c15ULL);
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

unsigned Combat::randomBelow(unsigned end) {
  const auto bound = static_cast<std::uint64_t>(end);
  const auto discard_limit = (std::uint64_t{0} - bound) % bound;
  auto value = nextRandom();
  while (value < discard_limit) value = nextRandom();
  return static_cast<unsigned>(value % bound);
}

void Combat::shuffle(std::vector<Card>& cards) {
  if (preview_) return;
  for (std::size_t i = cards.size(); i > 1; --i) {
    const auto swap =
        static_cast<std::size_t>(randomBelow(static_cast<unsigned>(i)));
    std::swap(cards[i - 1], cards[swap]);
  }
}

void Combat::drawTo(std::size_t count) {
  const auto& tuning = ContentCatalog::difficulty(difficulty);
  while (hand.size() < count) {
    if (draw.empty()) {
      draw.swap(discard);
      shuffle(draw);
      std::reverse(draw.begin(), draw.end());
    }
    if (draw.empty()) break;
    const unsigned roll = preview_ ? 99 : randomBelow(100);
    const auto fortune =
        preview_                                         ? Fortune::Middle
        : roll < static_cast<unsigned>(tuning.upperOdds) ? Fortune::Upper
        : roll < static_cast<unsigned>(tuning.upperOdds + tuning.middleOdds)
            ? Fortune::Middle
            : Fortune::Lower;
    hand.push_back({draw.back(), fortune});
    draw.pop_back();
  }
}

bool Combat::deal(unsigned normalCount, bool rollUltimate) {
  const auto retained = static_cast<std::size_t>(
      std::count_if(hand.begin(), hand.end(), [](const HandCard& item) {
        return ContentCatalog::isUltimate(item.card);
      }));
  drawTo(static_cast<std::size_t>(normalCount) + retained);
  const int chance =
      ContentCatalog::difficulty(difficulty).ultimateOddsPerTenThousand;
  if (!rollUltimate || preview_ || ultimate_seen_ || chance == 0 ||
      randomBelow(10000) >= static_cast<unsigned>(chance))
    return false;
  ultimate_seen_ = true;
  hand.push_back({hero == Hero::Guard ? Card::LegionKing : Card::Biohazard,
                  Fortune::Legendary});
  return true;
}

bool Combat::advanceStart() { return deal(hand_size_, true); }

bool Combat::canPay(std::size_t index) const {
  if (index >= hand.size() || !playerPhase || won() || lost()) return false;
  const Card card = hand[index].card;
  if (ContentCatalog::isLimitedHeal(card) &&
      (limited_heals_used_ >= 2 || last_heal_round_ == round))
    return false;
  return cardCost(hand[index]) <= energy;
}

bool Combat::playable(std::size_t index, int target) const {
  if (!canPay(index)) return false;
  if (target == -1) return canTargetSelf(index);
  return cardInfo(hand[index].card).targetsEnemy && target >= 0 &&
         static_cast<std::size_t>(target) < unitCount &&
         units[static_cast<std::size_t>(target)].hp > 0;
}

bool Combat::canTargetSelf(std::size_t index) const {
  if (index >= hand.size()) return false;
  const Card card = hand[index].card;
  return !cardInfo(card).targetsEnemy ||
         (!preview_ && card == Card::SmokeScreen);
}

int Combat::smokeTarget() const {
  int target = -1;
  int strongest = -1;
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp <= 0) continue;
    const auto action = intent(i, true);
    const int threat =
        ContentCatalog::isAttack(action.type) ? action.amount : 0;
    if (threat > strongest) {
      strongest = threat;
      target = static_cast<int>(i);
    }
  }
  return target;
}

std::optional<PlayResult> Combat::play(std::size_t index, int target) {
  if (!playable(index, target)) return std::nullopt;
  const auto item = hand[index];
  const Card card = item.card;
  if (target < 0 && card == Card::SmokeScreen) target = smokeTarget();
  const auto& info = cardInfo(card);
  const auto scale = [&](int value) { return adjusted(value, item.fortune); };
  hand.erase(hand.begin() + static_cast<std::ptrdiff_t>(index));
  energy -= cardCost(item);
  ++cards_played_;
  if (!ContentCatalog::isUltimate(card) && card != Card::BloodSiphon)
    discard.push_back(card);
  PlayResult result;
  result.target = target;
  const int before = shield;
  const int previous_hp = hp;
  shield = plus(shield, scale(info.shield));
  if (ContentCatalog::isLimitedHeal(card)) {
    last_heal_round_ = round;
    if (++limited_heals_used_ >= 2) {
      draw.erase(std::remove_if(draw.begin(), draw.end(),
                                ContentCatalog::isLimitedHeal),
                 draw.end());
      discard.erase(std::remove_if(discard.begin(), discard.end(),
                                   ContentCatalog::isLimitedHeal),
                    discard.end());
      hand.erase(
          std::remove_if(hand.begin(), hand.end(),
                         [](const HandCard& other) {
                           return ContentCatalog::isLimitedHeal(other.card);
                         }),
          hand.end());
    }
    hp = std::min(maxHp, plus(hp, scale(info.heal)));
  }
  if (card == Card::WarCry) drawTo(hand.size() + 1);
  if (card == Card::LegionKing) king = true;
  if (card == Card::Biohazard) biohazard = true;

  if (target >= 0) {
    auto& unit = units[static_cast<std::size_t>(target)];
    const bool burst = card == Card::Burst;
    const bool fixed_drain = card == Card::BloodSiphon;
    const bool physical = !burst;
    int base = info.damage;
    const int poison_percent = poisonBonusPercent(item.fortune);
    if (burst) {
      base = plus(scale(4),
                  scaleAmount(bounded(static_cast<long long>(unit.poison) * 2),
                              poison_percent));
      unit.poison = 0;

    } else {
      base = scale(base);
    }
    const int buffed = ContentCatalog::modifiedDamage(
        base, physical && weak > 0, physical && king);
    const int raw = card == Card::ShieldBash
                        ? ContentCatalog::shieldBashDamage(
                              before, shieldBashPercent(item.fortune), weak > 0,
                              unit.vulnerable > 0, king)
                        : ContentCatalog::modifiedDamage(
                              powered(buffed, burst && biohazard), false,
                              unit.vulnerable > 0);
    for (int i = 0; i < info.hits && unit.hp > 0; ++i) {
      const auto hit = splitEnemyHit(unit, raw, fixed_drain || burst);
      applyEnemyHit(unit, hit);
      result.blocked += hit.blocked;
      result.hits[static_cast<std::size_t>(i)] = hit.damage;
    }
    if (fixed_drain) hp = std::min(maxHp, plus(hp, scale(info.heal)));
    if (unit.hp > 0) {
      const int original_poison = unit.poison;
      const int added_poison =
          card == Card::Catalyst
              ? (unit.poison == 0 && !preview_
                     ? scale(2)
                     : scaleAmount(unit.poison, poison_percent))
              : scale(info.poison);
      unit.poison = plus(unit.poison, added_poison);
      result.poison = unit.poison - original_poison;
      unit.weak = std::max(unit.weak, info.weak);
      unit.vulnerable = std::max(unit.vulnerable, info.vulnerable);
      if (card == Card::PainFlare) {
        const auto tick = forecastPoison(unit);
        applyEnemyHit(unit, tick);
        result.poisonDamage = tick.damage;
      }
      if (core && !core_used_ &&
          (result.poison > 0 || info.weak > 0 || info.vulnerable > 0)) {
        core_used_ = true;
        result.core = true;
        shield = plus(shield, 2);
      }
    }
  }
  if (king && card != Card::LegionKing) shield = plus(shield, 1);
  result.gainedShield = shield - before;
  result.healed = hp - previous_hp;
  return result;
}

Hit Combat::forecastPoison(const Unit& unit) const {
  const int raw = ContentCatalog::modifiedDamage(
      powered(unit.poison, biohazard), false, unit.vulnerable > 0);
  return splitEnemyHit(unit, raw, true);
}

EnemyIntent Combat::intent(std::size_t index, bool forecast) const {
  const auto& unit = units[index];
  const int projected = forecast && playerPhase
                            ? std::max(1, unit.hp - forecastPoison(unit).damage)
                            : unit.hp;
  auto intent = ContentCatalog::enemyIntent(
      encounter, static_cast<unsigned>(index), difficulty, round, projected,
      unit.maxHp, unit.rageUsed, unit.charged);
  if (ContentCatalog::isAttack(intent.type))
    intent.amount = ContentCatalog::modifiedDamage(intent.amount, unit.weak > 0,
                                                   vulnerable > 0);
  return intent;
}

Hit Combat::tickEnemyPoison(std::size_t index) {
  auto& unit = units[index];
  if (!unit.hp || !unit.poison) return {};
  const auto hit = forecastPoison(unit);
  applyEnemyHit(unit, hit);
  --unit.poison;
  return hit;
}

Hit Combat::receive(int incoming) {
  Hit result;
  result.blocked = std::min(shield, incoming);
  shield -= result.blocked;
  result.damage = std::min(hp, incoming - result.blocked);
  hp -= result.damage;
  return result;
}

EnemyAction Combat::act(std::size_t index) {
  auto& unit = units[index];
  EnemyAction result;
  result.intent = intent(index);
  const auto& plan = result.intent;
  if (plan.enraged && plan.type != IntentType::Slam) unit.rageUsed = true;
  switch (plan.type) {
    case IntentType::Defend:
      unit.shield = std::max(unit.shield, plan.amount);
      break;
    case IntentType::Charge:
      unit.charged = true;
      break;
    case IntentType::Vulnerable:
      vulnerable = std::max(vulnerable, plan.amount);
      vulnerability_refreshed_ = true;
      break;
    case IntentType::Weaken:
      weak = std::max(weak, plan.amount);
      break;
    case IntentType::Slam:
    case IntentType::Attack:
    case IntentType::HeavyAttack:
      unit.charged = false;
      result.hit = receive(plan.amount);
      break;
  }
  unit.acted = true;
  unit.weak = std::max(0, unit.weak - 1);
  unit.vulnerable = std::max(0, unit.vulnerable - 1);
  return result;
}

std::optional<EnemyPhaseStart> Combat::startEnemyPhase() {
  if (!playerPhase || won() || lost()) return std::nullopt;
  playerPhase = false;
  weak = std::max(0, weak - 1);

  EnemyPhaseStart event;
  const auto afflicted = [](const Unit& unit) {
    return unit.hp > 0 && (unit.poison > 0 || unit.vulnerable > 0);
  };
  if (ring && (cards_played_ >= 3 ||
               std::any_of(units.begin(), units.end(), afflicted))) {
    const int before = shield;
    shield = plus(shield, 3);
    event.ringShield = shield - before;
  }
  return event;
}

bool Combat::nextRound() {
  if (!vulnerability_refreshed_) vulnerable = std::max(0, vulnerable - 1);
  vulnerability_refreshed_ = false;
  shield = ContentCatalog::nextRoundShield(hero, shield);
  cards_played_ = 0;
  core_used_ = false;
  for (auto& unit : units) unit.acted = false;
  for (const auto& card : hand) {
    if (!ContentCatalog::isUltimate(card.card)) discard.push_back(card.card);
  }
  hand.erase(std::remove_if(hand.begin(), hand.end(),
                            [](const HandCard& item) {
                              return !ContentCatalog::isUltimate(item.card);
                            }),
             hand.end());
  ++round;
  energy = static_cast<float>(maxEnergy);
  playerPhase = true;
  return advanceStart();
}

bool Combat::endTurn() {
  if (!startEnemyPhase()) return false;
  for (std::size_t i = 0; i < unitCount; ++i) tickEnemyPoison(i);
  if (won()) return true;
  for (std::size_t i = 0; i < unitCount && !lost(); ++i) {
    if (units[i].hp > 0) act(i);
  }
  if (!lost()) nextRound();
  return true;
}

bool Combat::won() const {
  return unitCount > 0 &&
         std::none_of(units.begin(), units.end(),
                      [](const Unit& unit) { return unit.hp > 0; });
}

std::uint64_t Combat::signature() const {
  auto value = random_;
  const auto mix = [&value](int element) {
    value ^= static_cast<std::uint64_t>(element) + 0x9e3779b97f4a7c15ULL +
             (value << 6) + (value >> 2);
  };
  for (int number :
       {hp, shield, round, maxEnergy, static_cast<int>(energy * 2), weak,
        vulnerable, limited_heals_used_, last_heal_round_, cards_played_})
    mix(number);
  for (bool flag :
       {king, biohazard, ultimate_seen_, core_used_, vulnerability_refreshed_})
    mix(flag);
  for (const auto& unit : units) {
    for (int number :
         {unit.hp, unit.shield, unit.poison, unit.weak, unit.vulnerable})
      mix(number);
    mix(unit.charged);
    mix(unit.rageUsed);
  }
  for (const auto& item : hand) {
    mix(static_cast<int>(item.card));
    mix(static_cast<int>(item.fortune));
  }
  mix(-1);
  for (Card card : draw) mix(static_cast<int>(card));
  mix(-2);
  for (Card card : discard) mix(static_cast<int>(card));
  return value;
}

int Combat::score() const {
  int score = hp * 21 + std::min(shield, 20) * 3 +
              static_cast<int>(energy * 2) - weak * 8 - vulnerable * 14 -
              round * 3 + (king || biohazard ? 65 : 0);
  for (const auto& unit : units) {
    score -= unit.hp * 10 + std::min(unit.shield, 24) * 4;
    const auto poison = forecastPoison(unit);
    score += poison.damage * 12 +
             (unit.hp > 0 ? unit.weak * 9 + unit.vulnerable * 6 : 32);
  }
  return score;
}

bool replayPlan(Combat state, const std::vector<Move>& moves) {
  for (const auto move : moves) {
    if (state.lost() || state.won()) return false;
    if (move.index < 0) {
      if (!state.endTurn()) return false;
    } else if (!state.play(static_cast<std::size_t>(move.index), move.target)) {
      return false;
    }
  }
  return state.won() && !state.lost();
}

std::optional<Plan> verifyHell(const Input& input, std::uint64_t initialSeed,
                               int limit) {
  if (input.difficulty != Difficulty::Hell || input.hp <= 0)
    return std::nullopt;
  struct Branch {
    Combat combat;
    std::vector<Move> moves;
    int priority;
  };
  for (int attempt = 0; attempt < limit; ++attempt) {
    const auto seed = initialSeed + static_cast<std::uint64_t>(attempt) *
                                        0x9e3779b97f4a7c15ULL;
    const auto beam_width =
        attempt < kNarrowBeamAttempts ? kBeamWidth : kRetryBeamWidth;
    Combat start(input, seed);
    std::vector<Branch> beam{{start, {}, start.score()}};
    std::unordered_set<std::uint64_t> visited{start.signature()};
    for (int step = 0; step < kMoveLimit && !beam.empty(); ++step) {
      std::vector<Branch> candidates;
      for (const auto& branch : beam) {
        std::optional<Plan> verified;
        const auto extend = [&](Move move) {
          Combat state = branch.combat;
          if (move.index < 0)
            state.endTurn();
          else if (!state.play(static_cast<std::size_t>(move.index),
                               move.target))
            return;
          if (state.lost()) return;
          if (state.won()) {
            auto moves = branch.moves;
            moves.push_back(move);
            if (replayPlan(start, moves))
              verified = Plan{start, seed, std::move(moves), attempt + 1};
            return;
          }
          if (state.round > kRoundLimit ||
              !visited.insert(state.signature()).second)
            return;
          auto moves = branch.moves;
          moves.push_back(move);
          const int priority = state.score();
          candidates.push_back({std::move(state), std::move(moves), priority});
        };
        const auto& combat = branch.combat;
        for (std::size_t i = 0; i < combat.hand.size() && !verified; ++i) {
          const auto& item = combat.hand[i];
          const auto prior =
              combat.hand.begin() + static_cast<std::ptrdiff_t>(i);
          if (!combat.canPay(i) ||
              std::any_of(combat.hand.begin(), prior,
                          [&item](const HandCard& previous) {
                            return sameOptions(item, previous);
                          }))
            continue;
          if (!cardInfo(item.card).targetsEnemy) {
            extend({static_cast<int>(i), -1});
          } else {
            for (std::size_t target = 0; target < combat.unitCount && !verified;
                 ++target)
              if (combat.units[target].hp > 0)
                extend({static_cast<int>(i), static_cast<int>(target)});
          }
        }
        if (!verified) extend({-1, -1});
        if (verified) return verified;
      }
      const auto stronger = [](const Branch& a, const Branch& b) {
        return a.priority > b.priority;
      };
      if (candidates.size() > beam_width) {
        std::partial_sort(
            candidates.begin(),
            candidates.begin() + static_cast<std::ptrdiff_t>(beam_width),
            candidates.end(), stronger);
        candidates.resize(beam_width);
      } else {
        std::sort(candidates.begin(), candidates.end(), stronger);
      }
      beam = std::move(candidates);
    }
  }
  return std::nullopt;
}

}  // namespace deckbuilder::solo
