#include "Coop/CoopCombat.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <utility>

namespace deckbuilder::coop {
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

int poisonBonusPercent(solo::Fortune fortune) {
  return fortune == solo::Fortune::Upper   ? 125
         : fortune == solo::Fortune::Lower ? 75
                                           : 100;
}

solo::Hit splitEnemyHit(const solo::Unit& unit, int incoming, bool bypass) {
  const int blocked = bypass ? 0 : std::min(unit.shield, incoming);
  return {std::min(unit.hp, incoming - blocked), blocked};
}

void applyEnemyHit(solo::Unit& unit, const solo::Hit& hit) {
  unit.shield -= hit.blocked;
  unit.hp -= hit.damage;
}

std::string serializeHand(const std::vector<solo::HandCard>& hand) {
  std::ostringstream out;
  for (std::size_t i = 0; i < hand.size(); ++i) {
    if (i) out << ',';
    out << static_cast<int>(hand[i].card) << ':'
        << static_cast<int>(hand[i].fortune) << ':'
        << (hand[i].upgraded ? 1 : 0);
  }
  return out.str();
}

std::string serializeCards(const std::vector<expansion::CardInstance>& cards) {
  std::ostringstream out;
  for (std::size_t i = 0; i < cards.size(); ++i) {
    if (i) out << ',';
    out << static_cast<int>(cards[i].card) << ':'
        << (cards[i].upgraded ? 1 : 0);
  }
  return out.str();
}

std::vector<solo::HandCard> parseHand(const std::string& text) {
  std::vector<solo::HandCard> result;
  if (text.empty()) return result;
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t end = text.find(',', start);
    const std::string token =
        text.substr(start, end == std::string::npos ? std::string::npos
                                                    : end - start);
    if (!token.empty()) {
      const std::size_t p1 = token.find(':');
      const std::size_t p2 =
          p1 == std::string::npos ? std::string::npos : token.find(':', p1 + 1);
      if (p1 != std::string::npos && p2 != std::string::npos) {
        const int card = std::atoi(token.substr(0, p1).c_str());
        const int fortune =
            std::atoi(token.substr(p1 + 1, p2 - p1 - 1).c_str());
        const int upgraded = std::atoi(token.substr(p2 + 1).c_str());
        result.push_back({static_cast<Card>(card),
                          static_cast<solo::Fortune>(fortune), upgraded != 0});
      }
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return result;
}

std::vector<expansion::CardInstance> parseCards(const std::string& text) {
  std::vector<expansion::CardInstance> result;
  if (text.empty()) return result;
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t end = text.find(',', start);
    const std::string token =
        text.substr(start, end == std::string::npos ? std::string::npos
                                                    : end - start);
    if (!token.empty()) {
      const std::size_t p1 = token.find(':');
      const int card = p1 == std::string::npos
                           ? std::atoi(token.c_str())
                           : std::atoi(token.substr(0, p1).c_str());
      const int upgraded =
          p1 == std::string::npos ? 0 : std::atoi(token.substr(p1 + 1).c_str());
      result.push_back({static_cast<Card>(card), upgraded != 0});
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return result;
}

}  // namespace

CoopCombat::CoopCombat(const CoopInput& input, std::uint64_t seed)
    : encounter_(input.encounter), difficulty_(input.difficulty), random_(seed) {
  unitCount = encounter_ == Encounter::Elite ? 2 : 1;
  for (std::size_t i = 0; i < unitCount; ++i) {
    const int amount = ContentCatalog::enemyMaxHp(
        encounter_, static_cast<unsigned>(i), difficulty_);
    units[i].hp = units[i].maxHp = amount * 2;
  }
  initializePlayer(players_[0], input.heroes[0], input.hp[0], input.wins,
                   input.deck[0], input.relics[0], input.upgradedIndex[0]);
  initializePlayer(players_[1], input.heroes[1], input.hp[1], input.wins,
                   input.deck[1], input.relics[1], input.upgradedIndex[1]);
  round = 1;
  turnOwner_ = TurnOwner::P1;
}

void CoopCombat::initializePlayer(
    CoopPlayerState& p, Hero hero, int hp, int wins,
    const std::vector<expansion::CardInstance>& deck,
    const std::vector<Relic>& relics,
    std::optional<std::size_t> upgradedIndex) {
  p = CoopPlayerState{};
  p.hero = hero;
  p.maxHp = ContentCatalog::heroMaxHp(hero, difficulty_);
  p.hp = std::clamp(hp, 0, p.maxHp);
  p.maxEnergy = ContentCatalog::maxEnergy(wins);
  p.energy = static_cast<float>(p.maxEnergy);

  for (const auto relic : relics) {
    switch (relic) {
      case Relic::StrengthBadge: p.badge = true; break;
      case Relic::GuardianRing: p.ring = true; break;
      case Relic::PoisonCore: p.core = true; break;
    }
  }
  p.shield = p.badge ? ContentCatalog::difficulty(difficulty_).badgeShield : 0;

  if (!deck.empty()) {
    p.draw = deck;
    if (upgradedIndex && *upgradedIndex < p.draw.size())
      p.draw[*upgradedIndex].upgraded = true;
  } else {
    const auto& info = ContentCatalog::hero(hero);
    for (Card card : info.startingDeck)
      p.draw.push_back(expansion::CardInstance{card, false});
  }

  shuffle(p.draw);
  std::reverse(p.draw.begin(), p.draw.end());
  drawTo(p, 4);
  rollUltimate(p);
}

std::uint64_t CoopCombat::nextRandom() {
  std::uint64_t x = (random_ += 0x9e3779b97f4a7c15ULL);
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

unsigned CoopCombat::randomBelow(unsigned end) {
  const auto bound = static_cast<std::uint64_t>(end);
  const auto discard_limit = (std::uint64_t{0} - bound) % bound;
  auto value = nextRandom();
  while (value < discard_limit) value = nextRandom();
  return static_cast<unsigned>(value % bound);
}

void CoopCombat::shuffle(std::vector<expansion::CardInstance>& cards) {
  for (std::size_t i = cards.size(); i > 1; --i) {
    const auto swap =
        static_cast<std::size_t>(randomBelow(static_cast<unsigned>(i)));
    std::swap(cards[i - 1], cards[swap]);
  }
}

void CoopCombat::drawTo(CoopPlayerState& p, std::size_t count) {
  const auto& tuning = ContentCatalog::difficulty(difficulty_);
  while (p.hand.size() < count) {
    if (p.draw.empty()) {
      p.draw.swap(p.discard);
      shuffle(p.draw);
      std::reverse(p.draw.begin(), p.draw.end());
    }
    if (p.draw.empty()) break;

    const unsigned roll = randomBelow(100);
    const auto fortune =
        roll < static_cast<unsigned>(tuning.upperOdds) ? solo::Fortune::Upper
        : roll < static_cast<unsigned>(tuning.upperOdds + tuning.middleOdds)
            ? solo::Fortune::Middle
            : solo::Fortune::Lower;
    const auto item = p.draw.back();
    p.hand.push_back({item.card, fortune, item.upgraded});
    p.draw.pop_back();
  }
}

void CoopCombat::rollUltimate(CoopPlayerState& p) {
  if (p.ultimateSeen) return;
  const int chance =
      ContentCatalog::difficulty(difficulty_).ultimateOddsPerTenThousand;
  if (chance == 0) return;
  if (randomBelow(10000) >= static_cast<unsigned>(chance)) return;
  p.ultimateSeen = true;
  p.hand.push_back({p.hero == Hero::Guard ? Card::LegionKing : Card::Biohazard,
                    solo::Fortune::Legendary});
}

bool CoopCombat::canPay(int playerIndex, std::size_t handIndex) const {
  if (playerIndex < 0 || playerIndex >= 2) return false;
  const auto& p = players_[static_cast<std::size_t>(playerIndex)];
  const bool active =
      (playerIndex == 0 && turnOwner_ == TurnOwner::P1) ||
      (playerIndex == 1 && turnOwner_ == TurnOwner::P2);
  if (!active || won() || lost() || handIndex >= p.hand.size()) return false;

  const Card card = p.hand[handIndex].card;
  if (ContentCatalog::isLimitedHeal(card) &&
      (p.limitedHealsUsed >= 2 || p.lastHealRound == round))
    return false;
  return solo::cardCost(p.hand[handIndex]) <= p.energy;
}

bool CoopCombat::canTargetSelf(int playerIndex, std::size_t handIndex) const {
  if (playerIndex < 0 || playerIndex >= 2) return false;
  const auto& p = players_[static_cast<std::size_t>(playerIndex)];
  if (handIndex >= p.hand.size()) return false;
  const Card card = p.hand[handIndex].card;
  return !cardInfo(card).targetsEnemy || card == Card::SmokeScreen;
}

bool CoopCombat::playable(int playerIndex, std::size_t handIndex,
                          int target) const {
  if (!canPay(playerIndex, handIndex)) return false;
  const auto& p = players_[static_cast<std::size_t>(playerIndex)];
  if (target == -1) return canTargetSelf(playerIndex, handIndex);
  return cardInfo(p.hand[handIndex].card).targetsEnemy &&
         target >= 0 && static_cast<std::size_t>(target) < unitCount &&
         units[static_cast<std::size_t>(target)].hp > 0;
}

int CoopCombat::smokeTarget() const {
  int target = -1;
  int strongest = -1;
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp <= 0) continue;
    const auto action = intent(i, chooseEnemyTarget(i), true);
    const int threat =
        ContentCatalog::isAttack(action.type) ? action.amount : 0;
    if (threat > strongest) {
      strongest = threat;
      target = static_cast<int>(i);
    }
  }
  return target;
}

std::optional<solo::PlayResult> CoopCombat::play(int playerIndex,
                                                 std::size_t handIndex,
                                                 int target) {
  if (!playable(playerIndex, handIndex, target)) return std::nullopt;
  auto& p = players_[static_cast<std::size_t>(playerIndex)];
  const auto item = p.hand[handIndex];
  const Card card = item.card;
  if (target < 0 && card == Card::SmokeScreen) target = smokeTarget();

  const auto values = expansion::upgradeValues(item.instance());
  const auto& info = values.info;
  const auto scale = [&](int value) {
    return solo::adjusted(value, item.fortune);
  };

  p.hand.erase(p.hand.begin() + static_cast<std::ptrdiff_t>(handIndex));
  p.energy -= solo::cardCost(item);
  ++p.cardsPlayed;
  if (!ContentCatalog::isUltimate(card) && card != Card::BloodSiphon)
    p.discard.push_back(item.instance());

  solo::PlayResult result;
  result.target = target;
  const int beforeShield = p.shield;
  const int previousHp = p.hp;
  p.shield = plus(p.shield, scale(info.shield));

  if (ContentCatalog::isLimitedHeal(card)) {
    p.lastHealRound = round;
    if (++p.limitedHealsUsed >= 2) {
      const auto limited = [](const expansion::CardInstance& other) {
        return ContentCatalog::isLimitedHeal(other.card);
      };
      p.draw.erase(std::remove_if(p.draw.begin(), p.draw.end(), limited),
                   p.draw.end());
      p.discard.erase(
          std::remove_if(p.discard.begin(), p.discard.end(), limited),
          p.discard.end());
      p.hand.erase(
          std::remove_if(p.hand.begin(), p.hand.end(),
                         [](const solo::HandCard& other) {
                           return ContentCatalog::isLimitedHeal(other.card);
                         }),
          p.hand.end());
    }
    p.hp = std::min(p.maxHp, plus(p.hp, scale(info.heal)));
  }

  if (values.drawCount > 0) drawTo(p, p.hand.size() + values.drawCount);
  if (card == Card::LegionKing) p.king = true;
  if (card == Card::Biohazard) p.biohazard = true;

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
        base, physical && p.weak > 0, physical && p.king);
    const int raw =
        card == Card::ShieldBash
            ? ContentCatalog::shieldBashDamage(
                  beforeShield,
                  solo::shieldBashPercent(item.fortune) +
                      values.shieldRatioBonus,
                  p.weak > 0, unit.vulnerable > 0, p.king)
            : ContentCatalog::modifiedDamage(
                  powered(buffed, burst && p.biohazard), false,
                  unit.vulnerable > 0);

    for (int i = 0; i < info.hits && unit.hp > 0; ++i) {
      const auto hit = splitEnemyHit(unit, raw, fixed_drain || burst);
      applyEnemyHit(unit, hit);
      result.blocked += hit.blocked;
      result.hits[static_cast<std::size_t>(i)] = hit.damage;
    }

    if (fixed_drain) p.hp = std::min(p.maxHp, plus(p.hp, scale(info.heal)));

    if (unit.hp > 0) {
      const int original_poison = unit.poison;
      const int added_poison =
          card == Card::Catalyst
              ? (unit.poison == 0 ? scale(2)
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

      if (p.core && !p.coreUsed &&
          (result.poison > 0 || info.weak > 0 || info.vulnerable > 0)) {
        p.coreUsed = true;
        result.core = true;
        p.shield = plus(p.shield, 2);
      }
    }
  }

  if (p.king && card != Card::LegionKing) p.shield = plus(p.shield, 1);

  result.gainedShield = p.shield - beforeShield;
  result.healed = p.hp - previousHp;

  if (won() || lost()) turnOwner_ = TurnOwner::Finished;
  return result;
}

solo::Hit CoopCombat::forecastPoison(const solo::Unit& unit) const {
  const int raw = ContentCatalog::modifiedDamage(
      powered(unit.poison, anyBiohazard()), false, unit.vulnerable > 0);
  return splitEnemyHit(unit, raw, true);
}

EnemyIntent CoopCombat::intent(std::size_t enemyIndex, int targetPlayer,
                                     bool forecast) const {
  const auto& unit = units[enemyIndex];
  const int projected =
      forecast && turnOwner_ != TurnOwner::Finished
          ? std::max(1, unit.hp - forecastPoison(unit).damage)
          : unit.hp;
  auto result = ContentCatalog::enemyIntent(
      encounter_, static_cast<unsigned>(enemyIndex), difficulty_, round,
      projected, unit.maxHp, unit.rageUsed, unit.charged);
  if (ContentCatalog::isAttack(result.type)) {
    const auto& target =
        players_[static_cast<std::size_t>(std::clamp(targetPlayer, 0, 1))];
    result.amount = ContentCatalog::modifiedDamage(
        result.amount, unit.weak > 0, target.vulnerable > 0);
  }
  return result;
}

int CoopCombat::chooseEnemyTarget(std::size_t enemyIndex) const {
  const bool p0Alive = players_[0].hp > 0;
  const bool p1Alive = players_[1].hp > 0;
  if (p0Alive && p1Alive)
    return static_cast<int>((static_cast<std::size_t>(round) + enemyIndex) % 2);
  return p0Alive ? 0 : 1;
}

solo::Hit CoopCombat::receive(CoopPlayerState& p, int incoming) {
  solo::Hit result;
  result.blocked = std::min(p.shield, incoming);
  p.shield -= result.blocked;
  result.damage = std::min(p.hp, incoming - result.blocked);
  p.hp -= result.damage;
  return result;
}

solo::Hit CoopCombat::tickEnemyPoison(std::size_t index) {
  auto& unit = units[index];
  if (!unit.hp || !unit.poison) return {};
  const auto hit = forecastPoison(unit);
  applyEnemyHit(unit, hit);
  --unit.poison;
  return hit;
}

solo::EnemyAction CoopCombat::actEnemy(std::size_t index, int targetPlayer) {
  auto& unit = units[index];
  auto& target =
      players_[static_cast<std::size_t>(std::clamp(targetPlayer, 0, 1))];
  solo::EnemyAction result;
  result.intent = intent(index, targetPlayer);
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
      target.vulnerable = std::max(target.vulnerable, plan.amount);
      target.vulnerabilityRefreshed = true;
      break;
    case IntentType::Weaken:
      target.weak = std::max(target.weak, plan.amount);
      break;
    case IntentType::Slam:
    case IntentType::Attack:
    case IntentType::HeavyAttack:
      unit.charged = false;
      result.hit = receive(target, plan.amount);
      break;
  }
  unit.acted = true;
  unit.weak = std::max(0, unit.weak - 1);
  unit.vulnerable = std::max(0, unit.vulnerable - 1);
  return result;
}

bool CoopCombat::anyAfflicted() const {
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp > 0 &&
        (units[i].poison > 0 || units[i].vulnerable > 0))
      return true;
  }
  return false;
}

solo::EnemyPhaseStart CoopCombat::startEnemyPhase() {
  const bool afflicted = anyAfflicted();
  solo::EnemyPhaseStart event;
  for (auto& p : players_) {
    p.weak = std::max(0, p.weak - 1);
    if (p.ring && (p.cardsPlayed >= 3 || afflicted)) {
      const int before = p.shield;
      p.shield = plus(p.shield, 3);
      event.ringShield = p.shield - before;
    }
  }
  return event;
}

void CoopCombat::runEnemyPhase() {
  startEnemyPhase();
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp > 0) tickEnemyPoison(i);
  }
  if (won()) {
    turnOwner_ = TurnOwner::Finished;
    return;
  }
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp <= 0) continue;
    if (lost()) {
      turnOwner_ = TurnOwner::Finished;
      return;
    }
    const int target = chooseEnemyTarget(i);
    actEnemy(i, target);
    if (lost()) {
      turnOwner_ = TurnOwner::Finished;
      return;
    }
  }
  if (won()) {
    turnOwner_ = TurnOwner::Finished;
    return;
  }
  nextRound();
}

bool CoopCombat::nextRound() {
  for (auto& p : players_) {
    if (!p.vulnerabilityRefreshed)
      p.vulnerable = std::max(0, p.vulnerable - 1);
    p.vulnerabilityRefreshed = false;
    p.shield = ContentCatalog::nextRoundShield(p.hero, p.shield);
    p.cardsPlayed = 0;
    p.coreUsed = false;
  }
  for (auto& unit : units) unit.acted = false;

  for (auto& p : players_) {
    for (const auto& card : p.hand) {
      if (!ContentCatalog::isUltimate(card.card))
        p.discard.push_back(card.instance());
    }
    p.hand.erase(
        std::remove_if(p.hand.begin(), p.hand.end(),
                       [](const solo::HandCard& item) {
                         return !ContentCatalog::isUltimate(item.card);
                       }),
        p.hand.end());
  }

  ++round;
  for (auto& p : players_) {
    p.energy = static_cast<float>(p.maxEnergy);
    const auto retained = static_cast<std::size_t>(std::count_if(
        p.hand.begin(), p.hand.end(), [](const solo::HandCard& item) {
          return ContentCatalog::isUltimate(item.card);
        }));
    drawTo(p, 4 + retained);
    rollUltimate(p);
  }
  turnOwner_ = TurnOwner::P1;
  return true;
}

bool CoopCombat::endPlayerTurn() {
  if (won() || lost() || turnOwner_ == TurnOwner::Finished) return false;
  if (turnOwner_ == TurnOwner::P1) {
    turnOwner_ = TurnOwner::P2;
    return true;
  }
  if (turnOwner_ == TurnOwner::P2) {
    runEnemyPhase();
    return true;
  }
  return false;
}

bool CoopCombat::won() const {
  if (unitCount == 0) return false;
  for (std::size_t i = 0; i < unitCount; ++i) {
    if (units[i].hp > 0) return false;
  }
  return true;
}

bool CoopCombat::lost() const {
  return players_[0].hp <= 0 || players_[1].hp <= 0;
}

net::NetMessage CoopCombat::makeStateMessage() const {
  net::NetMessage msg;
  msg.type = "STATE_SYNC";
  msg.fields["ENCOUNTER"] = std::to_string(static_cast<int>(encounter_));
  msg.fields["DIFFICULTY"] = std::to_string(static_cast<int>(difficulty_));
  msg.fields["ROUND"] = std::to_string(round);
  msg.fields["TURN"] = std::to_string(static_cast<int>(turnOwner_));
  msg.fields["UNIT_COUNT"] = std::to_string(unitCount);

  for (int i = 0; i < 2; ++i) {
    const auto& p = players_[static_cast<std::size_t>(i)];
    const std::string prefix = "P" + std::to_string(i) + "_";
    msg.fields[prefix + "HERO"] = std::to_string(static_cast<int>(p.hero));
    msg.fields[prefix + "HP"] = std::to_string(p.hp);
    msg.fields[prefix + "MAXHP"] = std::to_string(p.maxHp);
    msg.fields[prefix + "MAXENERGY"] = std::to_string(p.maxEnergy);
    msg.fields[prefix + "ENERGYHALF"] =
        std::to_string(static_cast<int>(std::lround(p.energy * 2.0f)));
    msg.fields[prefix + "SHIELD"] = std::to_string(p.shield);
    msg.fields[prefix + "WEAK"] = std::to_string(p.weak);
    msg.fields[prefix + "VULNERABLE"] = std::to_string(p.vulnerable);
    msg.fields[prefix + "KING"] = p.king ? "1" : "0";
    msg.fields[prefix + "BIOHAZARD"] = p.biohazard ? "1" : "0";
    msg.fields[prefix + "BADGE"] = p.badge ? "1" : "0";
    msg.fields[prefix + "RING"] = p.ring ? "1" : "0";
    msg.fields[prefix + "CORE"] = p.core ? "1" : "0";
    msg.fields[prefix + "ULTIMATESEEN"] = p.ultimateSeen ? "1" : "0";
    msg.fields[prefix + "CARDSPLAYED"] = std::to_string(p.cardsPlayed);
    msg.fields[prefix + "COREUSED"] = p.coreUsed ? "1" : "0";
    msg.fields[prefix + "LIMITEDHEALS"] =
        std::to_string(p.limitedHealsUsed);
    msg.fields[prefix + "LASTHEALROUND"] =
        std::to_string(p.lastHealRound);
    msg.fields[prefix + "VULNREFRESHED"] =
        p.vulnerabilityRefreshed ? "1" : "0";
    msg.fields[prefix + "HAND"] = serializeHand(p.hand);
    msg.fields[prefix + "DRAW"] = serializeCards(p.draw);
    msg.fields[prefix + "DISCARD"] = serializeCards(p.discard);
  }

  for (int i = 0; i < 2; ++i) {
    const auto& u = units[static_cast<std::size_t>(i)];
    const std::string prefix = "U" + std::to_string(i) + "_";
    msg.fields[prefix + "HP"] = std::to_string(u.hp);
    msg.fields[prefix + "MAXHP"] = std::to_string(u.maxHp);
    msg.fields[prefix + "SHIELD"] = std::to_string(u.shield);
    msg.fields[prefix + "POISON"] = std::to_string(u.poison);
    msg.fields[prefix + "WEAK"] = std::to_string(u.weak);
    msg.fields[prefix + "VULNERABLE"] = std::to_string(u.vulnerable);
    msg.fields[prefix + "CHARGED"] = u.charged ? "1" : "0";
    msg.fields[prefix + "RAGEUSED"] = u.rageUsed ? "1" : "0";
    msg.fields[prefix + "ACTED"] = u.acted ? "1" : "0";
  }
  return msg;
}

bool CoopCombat::applyState(const net::NetMessage& msg) {
  encounter_ = static_cast<Encounter>(
      msg.getInt("ENCOUNTER", static_cast<int>(Encounter::Normal)));
  difficulty_ = static_cast<Difficulty>(
      msg.getInt("DIFFICULTY", static_cast<int>(Difficulty::Standard)));
  round = msg.getInt("ROUND", 1);
  turnOwner_ = static_cast<TurnOwner>(msg.getInt("TURN", 0));
  unitCount = std::min<std::size_t>(
      2, static_cast<std::size_t>(msg.getInt("UNIT_COUNT", 1)));

  for (int i = 0; i < 2; ++i) {
    auto& p = players_[static_cast<std::size_t>(i)];
    const std::string prefix = "P" + std::to_string(i) + "_";
    p.hero = static_cast<Hero>(msg.getInt(prefix + "HERO", 0));
    p.hp = msg.getInt(prefix + "HP", 0);
    p.maxHp = msg.getInt(prefix + "MAXHP", 0);
    p.maxEnergy = msg.getInt(prefix + "MAXENERGY", 3);
    p.energy =
        static_cast<float>(msg.getInt(prefix + "ENERGYHALF", p.maxEnergy * 2)) *
        0.5f;
    p.shield = msg.getInt(prefix + "SHIELD", 0);
    p.weak = msg.getInt(prefix + "WEAK", 0);
    p.vulnerable = msg.getInt(prefix + "VULNERABLE", 0);
    p.king = msg.getInt(prefix + "KING", 0) != 0;
    p.biohazard = msg.getInt(prefix + "BIOHAZARD", 0) != 0;
    p.badge = msg.getInt(prefix + "BADGE", 0) != 0;
    p.ring = msg.getInt(prefix + "RING", 0) != 0;
    p.core = msg.getInt(prefix + "CORE", 0) != 0;
    p.ultimateSeen = msg.getInt(prefix + "ULTIMATESEEN", 0) != 0;
    p.cardsPlayed = msg.getInt(prefix + "CARDSPLAYED", 0);
    p.coreUsed = msg.getInt(prefix + "COREUSED", 0) != 0;
    p.limitedHealsUsed = msg.getInt(prefix + "LIMITEDHEALS", 0);
    p.lastHealRound = msg.getInt(prefix + "LASTHEALROUND", 0);
    p.vulnerabilityRefreshed =
        msg.getInt(prefix + "VULNREFRESHED", 0) != 0;
    p.hand = parseHand(msg.get(prefix + "HAND"));
    p.draw = parseCards(msg.get(prefix + "DRAW"));
    p.discard = parseCards(msg.get(prefix + "DISCARD"));
  }

  for (int i = 0; i < 2; ++i) {
    auto& u = units[static_cast<std::size_t>(i)];
    const std::string prefix = "U" + std::to_string(i) + "_";
    u.hp = msg.getInt(prefix + "HP", 0);
    u.maxHp = msg.getInt(prefix + "MAXHP", 0);
    u.shield = msg.getInt(prefix + "SHIELD", 0);
    u.poison = msg.getInt(prefix + "POISON", 0);
    u.weak = msg.getInt(prefix + "WEAK", 0);
    u.vulnerable = msg.getInt(prefix + "VULNERABLE", 0);
    u.charged = msg.getInt(prefix + "CHARGED", 0) != 0;
    u.rageUsed = msg.getInt(prefix + "RAGEUSED", 0) != 0;
    u.acted = msg.getInt(prefix + "ACTED", 0) != 0;
  }
  return true;
}
void CoopCombat::advanceToPlayer(int playerIndex) {
  if (won() || lost()) {
    turnOwner_ = TurnOwner::Finished;
    return;
  }
  turnOwner_ = (playerIndex == 1) ? TurnOwner::P2 : TurnOwner::P1;
}

solo::EnemyAction CoopCombat::actEnemyStep(std::size_t index,
                                           int targetPlayer) {
  return actEnemy(index, targetPlayer);
}

solo::Combat CoopCombat::makeViewForPlayer(int playerIndex) const {
  const int idx = std::clamp(playerIndex, 0, 1);
  const auto& p = players_[static_cast<std::size_t>(idx)];
  solo::Combat view;
  view.hero = p.hero;
  view.difficulty = difficulty_;
  view.encounter = encounter_;
  view.hp = p.hp;
  view.maxHp = p.maxHp;
  view.round = round;
  view.maxEnergy = p.maxEnergy;
  view.energy = p.energy;
  view.shield = p.shield;
  view.weak = p.weak;
  view.vulnerable = p.vulnerable;
  view.hand = p.hand;
  view.draw = p.draw;
  view.discard = p.discard;
  view.units = units;
  view.unitCount = unitCount;
  view.playerPhase =
      (idx == 0 && turnOwner_ == TurnOwner::P1) ||
      (idx == 1 && turnOwner_ == TurnOwner::P2);
  view.king = p.king;
  // 生化危机是全场效果，合并给两边
  view.biohazard = anyBiohazard();
  view.badge = p.badge;
  view.ring = p.ring;
  view.core = p.core;
  return view;
}

}  // namespace deckbuilder::coop