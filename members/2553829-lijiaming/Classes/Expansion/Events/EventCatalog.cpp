#include "AdventureEvent.h"

#include <algorithm>
#include <array>
#include <cassert>

namespace deckbuilder::expansion::events {
namespace {
constexpr std::array relics{Relic::StrengthBadge, Relic::PoisonCore, Relic::GuardianRing};

int maxHp(const EventContext& context) {
  return ContentCatalog::heroMaxHp(context.hero, context.difficulty);
}

int recover(EventContext& context, int amount) {
  const int added = std::min(amount, maxHp(context) - context.hp);
  context.hp += added;
  return added;
}

std::vector<Card> candidates(const EventContext& context, bool premium,
                             std::optional<Card> excluded = std::nullopt) {
  std::vector<Card> result;
  const auto add = [&](Card card) {
    if (card != excluded && validEventCard(card) &&
        std::find(result.begin(), result.end(), card) == result.end())
      result.push_back(card);
  };
  if (premium) {
    for (auto branch : {Encounter::Elite, Encounter::Infection})
      for (Card card : ContentCatalog::rewardCards(context.hero, branch, context.difficulty))
        add(card);
  } else {
    for (Card card : ContentCatalog::heroCards(context.hero)) add(card);
  }
  return result;
}

std::vector<Relic> unownedRelics(const EventContext& context) {
  std::vector<Relic> result;
  for (auto relic : relics)
    if (std::find(context.relics.begin(), context.relics.end(), relic) ==
        context.relics.end())
      result.push_back(relic);
  return result;
}

class Leave final : public EventEffect {
  ChoiceStatus check(const EventContext&, std::optional<std::size_t>) const override {
    return ChoiceStatus::Ok;
  }
  EventOutcome apply(EventContext&, std::optional<std::size_t>,
                     std::mt19937_64&) const override {
    return {};
  }
};

class Heal final : public EventEffect {
 public:
  Heal(int amount, bool percent = false) : amount_(amount), percent_(percent) {}

 private:
  ChoiceStatus check(const EventContext&, std::optional<std::size_t>) const override {
    return ChoiceStatus::Ok;
  }
  EventOutcome apply(EventContext& context, std::optional<std::size_t>,
                     std::mt19937_64&) const override {
    EventOutcome outcome;
    outcome.hpChange = recover(context, percent_ ? maxHp(context) * amount_ / 100 : amount_);
    return outcome;
  }

  int amount_;
  bool percent_;
};

class RelicOffer final : public EventEffect {
  ChoiceStatus check(const EventContext& context, std::optional<std::size_t>) const override {
    if (unownedRelics(context).empty()) return ChoiceStatus::NoRelic;
    return context.hp > 10 ? ChoiceStatus::Ok : ChoiceStatus::LowHealth;
  }
  EventOutcome apply(EventContext& context, std::optional<std::size_t>,
                     std::mt19937_64& random) const override {
    const auto pool = unownedRelics(context);
    const auto relic = pool[randomIndex(random, pool.size())];
    context.hp -= 10;
    context.relics.push_back(relic);
    EventOutcome outcome;
    outcome.hpChange = -10;
    outcome.relic = relic;
    return outcome;
  }
};

enum class CardEffect { Add, Exchange, Remove, Pact };

class CardOffer final : public EventEffect {
 public:
  explicit CardOffer(CardEffect type) : type_(type) {}

  bool needsCard() const override {
    return type_ == CardEffect::Exchange || type_ == CardEffect::Remove;
  }

 private:
  ChoiceStatus check(const EventContext& context,
                     std::optional<std::size_t> card) const override {
    if (needsCard()) {
      if (!card) return ChoiceStatus::CardRequired;
      if (*card >= context.deck.size()) return ChoiceStatus::InvalidCard;
      if (type_ == CardEffect::Remove && context.deck.size() <= context.minimumDeckSize)
        return ChoiceStatus::DeckLimit;
      return ChoiceStatus::Ok;
    }
    if (context.deck.size() >= MaximumDeckSize) return ChoiceStatus::DeckLimit;
    if (type_ == CardEffect::Pact && context.hp <= 1) return ChoiceStatus::LowHealth;
    return ChoiceStatus::Ok;
  }

  EventOutcome apply(EventContext& context, std::optional<std::size_t> slot,
                     std::mt19937_64& random) const override {
    EventOutcome outcome;
    if (type_ == CardEffect::Remove) {
      outcome.removedCard = context.deck[*slot];
      context.deck.erase(context.deck.begin() + static_cast<std::ptrdiff_t>(*slot));
      return outcome;
    }

    if (type_ == CardEffect::Exchange) outcome.removedCard = context.deck[*slot];
    const bool pact = type_ == CardEffect::Pact;
    const auto pool = candidates(context, pact,
        outcome.removedCard ? std::optional<Card>{outcome.removedCard->card} : std::nullopt);
    const auto reward = pool[randomIndex(random, pool.size())];
    outcome.addedCard = reward;
    if (type_ == CardEffect::Exchange) {
      context.deck[*slot] = CardInstance(reward);
    } else {
      context.deck.emplace_back(reward);
    }
    if (pact) {
      const int cost = std::max(1, (context.hp + 4) / 5);
      context.hp -= cost;
      outcome.hpChange = -cost;
    }
    return outcome;
  }

  CardEffect type_;
};

class DiceRoll final : public EventEffect {
  enum class Roll { Heal, Card, Damage };

  static std::vector<Roll> possible(const EventContext& context) {
    std::vector<Roll> rolls;
    if (context.hp < maxHp(context)) rolls.push_back(Roll::Heal);
    if (context.deck.size() < MaximumDeckSize) rolls.push_back(Roll::Card);
    if (context.hp > 1) rolls.push_back(Roll::Damage);
    return rolls;
  }

  ChoiceStatus check(const EventContext& context, std::optional<std::size_t>) const override {
    return possible(context).empty() ? ChoiceStatus::NoOutcome : ChoiceStatus::Ok;
  }
  EventOutcome apply(EventContext& context, std::optional<std::size_t>,
                     std::mt19937_64& random) const override {
    const auto pool = possible(context);
    EventOutcome outcome;
    switch (pool[randomIndex(random, pool.size())]) {
      case Roll::Heal:
        outcome.hpChange = recover(context, 8);
        break;
      case Roll::Card: {
        const auto cards = candidates(context, false);
        outcome.addedCard = cards[randomIndex(random, cards.size())];
        context.deck.emplace_back(*outcome.addedCard);
        break;
      }
      case Roll::Damage:
        outcome.hpChange = -std::min(6, context.hp - 1);
        context.hp += outcome.hpChange;
        break;
    }
    return outcome;
  }
};
}  // namespace

bool validRelic(Relic relic) {
  return std::find(relics.begin(), relics.end(), relic) != relics.end();
}

bool validEventCard(Card card) {
  return cardInfo(card).name[0] != '\0' && !ContentCatalog::isUltimate(card);
}

bool validContext(const EventContext& context) {
  if ((context.hero != Hero::Guard && context.hero != Hero::Alchemist) ||
      context.difficulty < Difficulty::Novice || context.difficulty > Difficulty::Hell ||
      context.hp <= 0 || context.hp > maxHp(context) || context.minimumDeckSize < 4 ||
      context.deck.size() < context.minimumDeckSize || context.deck.size() > MaximumDeckSize)
    return false;
  const auto& permitted = ContentCatalog::heroCards(context.hero);
  for (const auto& card : context.deck)
    if (!validEventCard(card.card) ||
        std::find(permitted.begin(), permitted.end(), card.card) == permitted.end())
      return false;
  for (auto relic : context.relics)
    if (!validRelic(relic) ||
        std::count(context.relics.begin(), context.relics.end(), relic) != 1)
      return false;
  return true;
}

std::size_t randomIndex(std::mt19937_64& random, std::size_t count) {
  assert(count > 0);
  const auto bound = static_cast<std::uint64_t>(count);
  const auto cutoff = (std::uint64_t{0} - bound) % bound;
  auto value = random();
  while (value < cutoff) value = random();
  return static_cast<std::size_t>(value % bound);
}

const std::vector<AdventureEvent>& eventCatalog() {
  static const Leave leave;
  static const Heal chestHeal(8), springHeal(20, true), campHeal(15);
  static const RelicOffer relic;
  static const CardOffer draw(CardEffect::Add), exchange(CardEffect::Exchange),
      remove(CardEffect::Remove), pact(CardEffect::Pact);
  static const DiceRoll dice;
  static const std::vector<AdventureEvent> catalog{
      {EventId::Altar, "神秘祭坛", "石座上浮着一件遗物，凹槽里留有血迹。",
       "backgrounds/observatory_title.png", {{"支付 10 生命，取得随机遗物", relic}, {"离开", leave}}},
      {EventId::Chest, "古老宝箱", "宝箱里放着一叠卡牌和一瓶药剂。",
       "backgrounds/reward_bg.png", {{"取得随机卡牌", draw}, {"恢复 8 生命", chestHeal}}},
      {EventId::Spring, "神秘泉水", "泉水映出一张陌生的卡牌。",
       "backgrounds/map_bg.png", {{"恢复最大生命的 20%", springHeal}, {"取得随机卡牌", draw}}},
      {EventId::Traveller, "流浪旅人", "旅人摊开牌袋，示意用一张牌交换。",
       "backgrounds/map_bg.png", {{"选择一张牌交换", exchange}, {"拒绝交易", leave}}},
      {EventId::Camp, "废弃营地", "营火已灭，补给仍留在原地。",
       "backgrounds/map_bg.png", {{"恢复 15 生命", campHeal}, {"取得随机卡牌", draw}}},
      {EventId::Pact, "恶魔契约", "签字栏旁写着献祭代价与分支奖励。",
       "backgrounds/boss_battle_bg.png", {{"支付当前生命的 20%，取得分支奖励牌", pact}, {"拒绝契约", leave}}},
      {EventId::Stele, "遗忘石碑", "只要刻下一张卡牌的名字，它就会从牌组中消失。",
       "backgrounds/observatory_title.png", {{"选择要删除的卡牌", remove}, {"离开", leave}}},
      {EventId::Dice, "命运骰子", "骰子可能带来治疗、卡牌或生命损失。",
       "backgrounds/reward_bg.png", {{"掷骰", dice}, {"放弃挑战", leave}}},
  };
  return catalog;
}

const AdventureEvent* findEvent(EventId id) {
  const auto& events = eventCatalog();
  const auto found = std::find_if(events.begin(), events.end(),
                                  [id](const AdventureEvent& event) { return event.id == id; });
  return found == events.end() ? nullptr : &*found;
}
}  // namespace deckbuilder::expansion::events
