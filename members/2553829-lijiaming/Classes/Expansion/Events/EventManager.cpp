#include "EventManager.h"

#include <utility>

namespace deckbuilder::expansion::events {
namespace {
bool validOutcome(EventId event, const EventReceipt& receipt) {
  const auto& result = receipt.outcome;
  if ((result.addedCard && !validEventCard(*result.addedCard)) ||
      (result.removedCard && !validEventCard(result.removedCard->card)) ||
      (result.relic && !validRelic(*result.relic)) ||
      (receipt.cardIndex && *receipt.cardIndex >= MaximumDeckSize))
    return false;

  const bool added = result.addedCard.has_value();
  const bool removed = result.removedCard.has_value();
  const bool relic = result.relic.has_value();
  const int hp = result.hpChange;
  const bool noReward = !added && !removed && !relic;
  if (receipt.choice == 1) {
    if (event == EventId::Chest) return noReward && hp >= 0 && hp <= 8;
    if (event == EventId::Spring || event == EventId::Camp)
      return added && !removed && !relic && hp == 0;
    return noReward && hp == 0;
  }
  switch (event) {
    case EventId::Altar: return !added && !removed && relic && hp == -10;
    case EventId::Chest: return added && !removed && !relic && hp == 0;
    case EventId::Spring: return noReward && hp >= 0 && hp <= 8;
    case EventId::Traveller:
      return added && removed && !relic && hp == 0 &&
             *result.addedCard != result.removedCard->card;
    case EventId::Camp: return noReward && hp >= 0 && hp <= 15;
    case EventId::Pact: return added && !removed && !relic && hp >= -9 && hp < 0;
    case EventId::Stele: return !added && removed && !relic && hp == 0;
    case EventId::Dice:
      return !removed && !relic &&
             (added ? hp == 0 : hp != 0 && hp >= -6 && hp <= 8);
  }
  return false;
}

std::uint64_t nodeSeed(std::uint64_t seed, std::size_t node) {
  return seed ^ (0x9e3779b97f4a7c15ULL * (node + 1));
}
}  // namespace

std::optional<EventManager> EventManager::restore(const EventState& state) {
  if (state.slots[0].event && state.slots[0].event == state.slots[1].event)
    return std::nullopt;
  for (const auto& slot : state.slots) {
    if (!slot.event) {
      if (slot.receipt) return std::nullopt;
      continue;
    }
    const auto* event = findEvent(*slot.event);
    if (!event) return std::nullopt;
    if (!slot.receipt) continue;
    const auto& receipt = *slot.receipt;
    if (receipt.choice >= event->choices.size() ||
        event->choices[receipt.choice].effect.needsCard() != receipt.cardIndex.has_value() ||
        !validOutcome(*slot.event, receipt))
      return std::nullopt;
  }
  EventManager manager(state.seed);
  manager.state_ = state;
  return manager;
}

const AdventureEvent* EventManager::open(std::size_t node, const EventContext& context) {
  if (node >= state_.slots.size() || !validContext(context)) return nullptr;
  auto& slot = state_.slots[node];
  if (slot.event) return findEvent(*slot.event);
  const auto other = state_.slots[1 - node].event;
  std::vector<EventId> pool;
  for (const auto& event : eventCatalog()) {
    if (event.id == other) continue;
    if (event.id == EventId::Altar &&
        event.choices.front().effect.check(context, std::nullopt) == ChoiceStatus::NoRelic)
      continue;
    pool.push_back(event.id);
  }
  std::mt19937_64 random(nodeSeed(state_.seed, node));
  slot.event = pool[randomIndex(random, pool.size())];
  return findEvent(*slot.event);
}

ChoiceStatus EventManager::canChoose(std::size_t node, std::size_t choice,
                                     const EventContext& context,
                                     std::optional<std::size_t> card) const {
  if (node >= state_.slots.size() || !state_.slots[node].event) return ChoiceStatus::NotOpened;
  const auto& slot = state_.slots[node];
  if (slot.receipt) return ChoiceStatus::Resolved;
  if (!validContext(context)) return ChoiceStatus::InvalidContext;
  const auto* event = findEvent(*slot.event);
  if (choice >= event->choices.size()) return ChoiceStatus::UnknownChoice;
  const auto& effect = event->choices[choice].effect;
  if (card && !effect.needsCard()) return ChoiceStatus::InvalidCard;
  return effect.check(context, card);
}

ChoiceStatus EventManager::settle(std::size_t node, std::size_t choice, EventContext& context,
                                  std::optional<std::size_t> card) {
  const auto checked = canChoose(node, choice, context, card);
  if (checked != ChoiceStatus::Ok) return checked;
  auto& slot = state_.slots[node];
  const auto* event = findEvent(*slot.event);
  auto next = context;
  std::mt19937_64 random(nodeSeed(state_.seed, node) ^ 0xd1b54a32d192ed03ULL);
  const EventReceipt receipt{choice, card, event->choices[choice].effect.apply(next, card, random)};
  if (!validContext(next) || !validOutcome(event->id, receipt))
    return ChoiceStatus::InvalidContext;
  context = std::move(next);
  slot.receipt = receipt;
  return ChoiceStatus::Ok;
}
}  // namespace deckbuilder::expansion::events
