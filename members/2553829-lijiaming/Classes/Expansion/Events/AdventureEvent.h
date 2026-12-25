#pragma once

#include <cstdint>
#include <optional>
#include <random>
#include <vector>

#include "Expansion/Upgrade/CardUpgrade.h"

namespace deckbuilder::expansion::events {
enum class EventId { Altar, Chest, Spring, Traveller, Camp, Pact, Stele, Dice };

enum class ChoiceStatus {
  Ok, InvalidContext, NotOpened, Resolved, UnknownChoice,
  CardRequired, InvalidCard, DeckLimit, LowHealth, NoRelic, NoOutcome
};

struct EventContext {
  Hero hero;
  Difficulty difficulty;
  int hp;
  std::vector<CardInstance> deck;
  std::vector<Relic> relics;
  std::size_t minimumDeckSize = 4;
};

struct EventOutcome {
  int hpChange = 0;
  std::optional<Card> addedCard;
  std::optional<CardInstance> removedCard;
  std::optional<Relic> relic;
};

class EventEffect {
 public:
  virtual ~EventEffect() = default;
  virtual bool needsCard() const { return false; }
  virtual ChoiceStatus check(const EventContext& context,
                             std::optional<std::size_t> card) const = 0;
  virtual EventOutcome apply(EventContext& context, std::optional<std::size_t> card,
                             std::mt19937_64& random) const = 0;
};

struct EventChoice {
  const char* label;
  const EventEffect& effect;
};

struct AdventureEvent {
  EventId id;
  const char* name;
  const char* description;
  const char* illustration;
  std::vector<EventChoice> choices;
};

inline constexpr std::size_t MaximumDeckSize = 12;
bool validContext(const EventContext& context);
bool validRelic(Relic relic);
bool validEventCard(Card card);

const std::vector<AdventureEvent>& eventCatalog();
const AdventureEvent* findEvent(EventId id);
std::size_t randomIndex(std::mt19937_64& random, std::size_t count);
}  // namespace deckbuilder::expansion::events
