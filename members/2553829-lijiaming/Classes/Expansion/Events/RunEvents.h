#pragma once

#include "EventManager.h"

namespace deckbuilder::expansion::events {
struct RunEventState {
  EventState events;
  std::array<std::optional<std::size_t>, 2> targets{};
};

struct DeckEntry {
  std::size_t id;
  Card card;
};

std::optional<std::vector<DeckEntry>> buildDeck(Hero hero, const std::vector<Card>& rewards,
                                               const RunEventState* state);
}  // namespace deckbuilder::expansion::events
