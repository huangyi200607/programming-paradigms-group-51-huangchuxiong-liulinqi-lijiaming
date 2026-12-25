#pragma once

#include <array>

#include "AdventureEvent.h"

namespace deckbuilder::expansion::events {
struct EventReceipt {
  std::size_t choice;
  std::optional<std::size_t> cardIndex;
  EventOutcome outcome;
};

struct EventSlot {
  std::optional<EventId> event;
  std::optional<EventReceipt> receipt;
};

struct EventState {
  std::uint64_t seed;
  std::array<EventSlot, 2> slots{};
};

class EventManager {
 public:
  explicit EventManager(std::uint64_t seed) : state_{seed} {}

  const EventState& state() const { return state_; }
  static std::optional<EventManager> restore(const EventState& state);
  const AdventureEvent* open(std::size_t node, const EventContext& context);
  ChoiceStatus canChoose(std::size_t node, std::size_t choice,
                         const EventContext& context,
                         std::optional<std::size_t> card = std::nullopt) const;
  ChoiceStatus settle(std::size_t node, std::size_t choice, EventContext& context,
                      std::optional<std::size_t> card = std::nullopt);

 private:
  EventState state_;
};
}  // namespace deckbuilder::expansion::events
