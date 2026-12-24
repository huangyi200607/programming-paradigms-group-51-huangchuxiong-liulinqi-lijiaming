#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#include "Expansion/Persistence/EventStateCodec.h"
#include "Persistence/RecordFile.h"

using namespace deckbuilder;
using namespace deckbuilder::expansion;
using namespace deckbuilder::expansion::events;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

EventContext adventure(int hp = 24) {
  return {Hero::Guard, Difficulty::Standard, hp,
          {Card::Slash, Card::RaiseShield, Card::ShieldBash, Card::Slash,
           Card::WarCry, Card::RaiseShield, Card::RaiseShield},
          {Relic::StrengthBadge, Relic::GuardianRing}};
}

EventManager pending(EventId event, std::uint64_t seed = 5) {
  EventState state{seed};
  state.slots[0].event = event;
  const auto manager = EventManager::restore(state);
  require(manager.has_value(), "could not create pending fixture");
  return *manager;
}

void testDraw() {
  require(eventCatalog().size() == 8, "unexpected event count");
  auto state = adventure();
  bool sawAltar = false;
  for (std::uint64_t seed = 0; seed < 64; ++seed) {
    EventManager first(seed), second(seed);
    for (std::size_t slot = 0; slot < 2; ++slot) {
      const auto* event = first.open(slot, state);
      require(event && second.open(slot, state) == event && first.open(slot, state) == event,
              "opening the same node redrew the event or broke seed determinism");
      if (event->id == EventId::Altar) sawAltar = true;
    }
    require(first.state().slots[0].event != first.state().slots[1].event,
            "a run drew the same event twice");
  }
  require(sawAltar, "altar never appeared with an available relic");

  state.relics.push_back(Relic::PoisonCore);
  for (std::uint64_t seed = 0; seed < 32; ++seed) {
    EventManager game(seed);
    const auto* event = game.open(0, state);
    require(event && event->id != EventId::Altar, "altar drew with no new relic available");
  }
}

void testRewardsAndBoundaries() {
  auto context = adventure(10);
  auto altar = pending(EventId::Altar);
  require(altar.settle(0, 0, context) == ChoiceStatus::LowHealth &&
              context.hp == 10 && context.relics.size() == 2 && !altar.state().slots[0].receipt,
          "life cost depleted HP or consumed the unchosen event");
  context.hp = 11;
  require(altar.settle(0, 0, context) == ChoiceStatus::Ok &&
              context.hp == 1 && context.relics.back() == Relic::PoisonCore &&
              altar.settle(0, 0, context) == ChoiceStatus::Resolved && context.relics.size() == 3,
          "altar failed to add an unowned relic exactly once");

  auto chest = pending(EventId::Chest);
  require(chest.settle(0, 0, context) == ChoiceStatus::Ok && context.deck.size() == 8 &&
              validEventCard(context.deck.back().card) && !context.deck.back().upgraded,
          "chest did not add a regular card");

  for (const auto event : {EventId::Chest, EventId::Spring, EventId::Camp}) {
    auto heal = pending(event);
    auto wounded = adventure(32);
    require(heal.settle(0, event == EventId::Chest ? 1 : 0, wounded) == ChoiceStatus::Ok &&
                wounded.hp == 34 && heal.state().slots[0].receipt->outcome.hpChange == 2,
            "healing exceeded max HP or recorded an incorrect amount");
  }
  auto spring = pending(EventId::Spring);
  auto wounded = adventure(20);
  require(spring.settle(0, 0, wounded) == ChoiceStatus::Ok && wounded.hp == 26,
          "spring did not heal 20 percent of maximum HP rounded down");

  auto pact = pending(EventId::Pact);
  auto buyer = adventure(1);
  require(pact.settle(0, 0, buyer) == ChoiceStatus::LowHealth, "pact could reduce HP to zero");
  buyer.hp = 26;
  require(pact.settle(0, 0, buyer) == ChoiceStatus::Ok && buyer.hp == 20 &&
              buyer.deck.size() == 8 && validEventCard(buyer.deck.back().card),
          "pact did not deduct rounded cost and grant a legal card");
  const auto elite = ContentCatalog::rewardCards(buyer.hero, Encounter::Elite, buyer.difficulty);
  const auto infection = ContentCatalog::rewardCards(buyer.hero, Encounter::Infection, buyer.difficulty);
  const auto card = buyer.deck.back().card;
  require(std::find(elite.begin(), elite.end(), card) != elite.end() ||
              std::find(infection.begin(), infection.end(), card) != infection.end(),
          "pact card did not come from a branch reward");

  auto full = adventure();
  full.deck.resize(MaximumDeckSize, CardInstance(Card::Slash));
  auto capped = pending(EventId::Chest);
  require(capped.settle(0, 0, full) == ChoiceStatus::DeckLimit &&
              capped.settle(0, 1, full) == ChoiceStatus::Ok,
          "full deck accepted a reward or lost the alternative option");
}

void testDeckChangesAndDice() {
  auto context = adventure();
  context.deck.front().upgraded = true;
  auto traveller = pending(EventId::Traveller);
  require(traveller.settle(0, 0, context) == ChoiceStatus::CardRequired &&
              traveller.settle(0, 0, context, 30) == ChoiceStatus::InvalidCard &&
              traveller.settle(0, 0, context, 0) == ChoiceStatus::Ok &&
              context.deck.size() == 7 && context.deck[3].card == Card::Slash &&
              !context.deck[3].upgraded && context.deck.front().card != Card::Slash &&
              traveller.state().slots[0].receipt->outcome.removedCard->upgraded,
          "trade did not isolate the selected upgraded card");

  auto stele = pending(EventId::Stele);
  context.minimumDeckSize = 5;
  context.deck.erase(context.deck.begin() + 5, context.deck.end());
  require(stele.settle(0, 0, context, 1) == ChoiceStatus::DeckLimit, "deletion shrank the deck below draw size");
  context.deck.emplace_back(Card::RaiseShield);
  require(stele.settle(0, 0, context, 1) == ChoiceStatus::Ok && context.deck.size() == 5,
          "legal deletion failed");
  auto invalid = adventure();
  invalid.deck.front() = Card::LegionKing;
  auto manager = pending(EventId::Dice);
  require(manager.settle(0, 0, invalid) == ChoiceStatus::InvalidContext,
          "event accepted a temporary combat card");
  bool gain = false;
  bool loss = false;
  for (std::uint64_t seed = 0; seed < 64; ++seed) {
    auto dice = pending(EventId::Dice, seed);
    auto before = adventure(5);
    require(dice.settle(0, 0, before) == ChoiceStatus::Ok && before.hp >= 1,
            "dice reduced health to zero");
    gain = gain || before.hp > 5 || before.deck.size() > 7;
    loss = loss || before.hp < 5;
  }
  require(gain && loss, "dice did not produce both positive and negative results");
}

void testDiskRoundTrip() {
  auto manager = pending(EventId::Traveller);
  auto context = adventure();
  context.deck.front().upgraded = true;
  require(manager.open(1, context) != nullptr &&
              manager.settle(0, 0, context, 0) == ChoiceStatus::Ok,
          "could not generate event state for save");
  const std::filesystem::path path = "event-system-test.record";
  constexpr char kind[] = "DeckBuilderEventTest";
  require(persistence::writeRecord(path, kind, encodeEventState(manager.state())) ==
              persistence::FileStatus::Ok,
          "event state write failed");
  const auto file = persistence::readRecord(path, kind);
  const auto state = decodeEventState(file.payload);
  require(file.status == persistence::FileStatus::Ok && state &&
              encodeEventState(*state) == encodeEventState(manager.state()),
          "pending or claimed event state did not round trip");
  auto restored = EventManager::restore(*state);
  auto shadow = context;
  require(restored && restored->settle(0, 0, context, 0) == ChoiceStatus::Resolved &&
              restored->open(1, context) == manager.open(1, context) &&
              restored->settle(1, 1, context) == ChoiceStatus::Ok &&
              manager.settle(1, 1, shadow) == ChoiceStatus::Ok &&
              context.hp == shadow.hp && context.deck == shadow.deck &&
              context.relics == shadow.relics &&
              encodeEventState(restored->state()) == encodeEventState(manager.state()),
          "reload repeated a reward or could not continue to the next event");
  require(!decodeEventState(encodeEventState(*state) + "extra"), "trailing data was accepted");
  auto corrupt = *state;
  corrupt.slots[0].receipt->choice = 12;
  require(!decodeEventState(encodeEventState(corrupt)), "invalid persisted choice was accepted");
  std::filesystem::remove(path);
}
}  // namespace

int main() {
  try {
    testDraw();
    testRewardsAndBoundaries();
    testDeckChangesAndDice();
    testDiskRoundTrip();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
