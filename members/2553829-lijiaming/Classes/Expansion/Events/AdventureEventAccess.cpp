#include "AdventureRun.h"

#include <algorithm>
#include <utility>

namespace deckbuilder::expansion::events {
std::optional<std::vector<DeckEntry>> buildDeck(Hero hero, const std::vector<Card>& rewards,
                                               const RunEventState* state) {
  const auto& base = ContentCatalog::hero(hero).startingDeck;
  std::vector<DeckEntry> deck;
  for (std::size_t i = 0; i < 4; ++i) deck.push_back({i, base[i]});
  for (std::size_t i = rewards.size(); i > 0; --i)
    deck.push_back({base.size() + i - 1, rewards[i - 1]});
  for (std::size_t i = 4; i < base.size(); ++i) deck.push_back({i, base[i]});
  if (!state) return deck;

  const auto& permitted = ContentCatalog::heroCards(hero);
  for (std::size_t node = 0; node < state->events.slots.size(); ++node) {
    const auto& receipt = state->events.slots[node].receipt;
    const auto target = state->targets[node];
    if (!receipt) {
      if (target) return std::nullopt;
      continue;
    }
    const auto& result = receipt->outcome;
    if (result.removedCard.has_value() != target.has_value()) return std::nullopt;
    if (result.addedCard &&
        std::find(permitted.begin(), permitted.end(), *result.addedCard) == permitted.end())
      return std::nullopt;

    if (target) {
      const auto found = std::find_if(deck.begin(), deck.end(),
          [target](const DeckEntry& entry) { return entry.id == *target; });
      if (found == deck.end() || found->card != result.removedCard->card ||
          result.removedCard->upgraded)
        return std::nullopt;
      if (result.addedCard) found->card = *result.addedCard;
      else deck.erase(found);
    } else if (result.addedCard) {
      deck.push_back({16 + node, *result.addedCard});
    }
  }
  const std::size_t minimum = rewards.empty() ? 4 : 5;
  if (deck.size() < minimum || deck.size() > MaximumDeckSize) return std::nullopt;
  return deck;
}
}  // namespace deckbuilder::expansion::events

namespace deckbuilder {
namespace events = expansion::events;

const events::EventSlot* AdventureRun::eventSlot(std::size_t node) const {
  if (!eventState_ || node >= eventState_->events.slots.size()) return nullptr;
  const auto& slot = eventState_->events.slots[node];
  return slot.event ? &slot : nullptr;
}

bool AdventureRun::canVisitEvent(std::size_t node) const {
  if (phase_ != Phase::Map || hp_ <= 0 || node >= 2) return false;
  const auto* slot = eventSlot(node);
  if (slot && slot->receipt) return true;
  return completedCount_ == static_cast<int>(node + 1) &&
         (node == 0 || (!resupplied_ && active_ != Encounter::Boss));
}

std::vector<Relic> AdventureRun::eventRelics() const {
  std::vector<Relic> result;
  if (!eventState_) return result;
  for (const auto& slot : eventState_->events.slots) {
    if (slot.receipt && slot.receipt->outcome.relic)
      result.push_back(*slot.receipt->outcome.relic);
  }
  return result;
}

std::vector<Relic> AdventureRun::equippedRelics() const {
  auto result = ContentCatalog::equippedRelics(hero_, completedCount_);
  for (auto relic : eventRelics()) {
    if (std::find(result.begin(), result.end(), relic) == result.end()) result.push_back(relic);
  }
  return result;
}

events::EventContext AdventureRun::eventContext() const {
  events::EventContext context{hero_, difficulty_, hp_, {}, equippedRelics(), openingHandSize()};
  const auto deck = battleDeck();
  for (std::size_t i = 0; i < deck.size(); ++i)
    context.deck.emplace_back(deck[i], upgradedDeckIndex_ == i);
  return context;
}

const events::AdventureEvent* AdventureRun::openEvent(std::size_t node, std::uint64_t seed) {
  if (!canVisitEvent(node)) return nullptr;
  if (const auto* slot = eventSlot(node)) return events::findEvent(*slot->event);
  auto manager = eventState_ ? events::EventManager::restore(eventState_->events)
                            : std::optional<events::EventManager>{events::EventManager(seed)};
  if (!manager) return nullptr;
  const auto* event = manager->open(node, eventContext());
  if (event) {
    if (!eventState_) eventState_ = events::RunEventState{manager->state()};
    else eventState_->events = manager->state();
  }
  return event;
}

events::ChoiceStatus AdventureRun::checkEventChoice(
    std::size_t node, std::size_t choice, std::optional<std::size_t> card) const {
  if (!canVisitEvent(node) || !eventState_) return events::ChoiceStatus::NotOpened;
  const auto manager = events::EventManager::restore(eventState_->events);
  return manager ? manager->canChoose(node, choice, eventContext(), card)
                 : events::ChoiceStatus::InvalidContext;
}

events::ChoiceStatus AdventureRun::chooseEvent(
    std::size_t node, std::size_t choice, std::optional<std::size_t> card) {
  const auto status = checkEventChoice(node, choice, card);
  if (status != events::ChoiceStatus::Ok) return status;
  auto next = *eventState_;
  const auto deck = events::buildDeck(hero_, rewards_, &next);
  if (!deck) return events::ChoiceStatus::InvalidContext;
  auto manager = events::EventManager::restore(next.events);
  auto context = eventContext();
  const auto result = manager->settle(node, choice, context, card);
  if (result != events::ChoiceStatus::Ok) return result;
  next.events = manager->state();
  if (card) next.targets[node] = (*deck)[*card].id;

  const auto resolvedDeck = events::buildDeck(hero_, rewards_, &next);
  if (!resolvedDeck || resolvedDeck->size() != context.deck.size() ||
      !std::equal(resolvedDeck->begin(), resolvedDeck->end(), context.deck.begin(),
                  [](const auto& actual, const auto& expected) { return actual.card == expected.card; }))
    return events::ChoiceStatus::InvalidContext;
  hp_ = context.hp;
  eventState_ = std::move(next);
  return events::ChoiceStatus::Ok;
}
}  // namespace deckbuilder
