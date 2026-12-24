#include "EventStateCodec.h"

#include <algorithm>
#include <charconv>
#include <locale>
#include <sstream>

namespace deckbuilder::expansion::events {
std::string encodeEventState(const EventState& state) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << state.seed << '\n';
  for (const auto& slot : state.slots) {
    out << (slot.event ? static_cast<int>(*slot.event) : -1) << ' ';
    if (!slot.receipt) {
      out << "-1\n";
      continue;
    }
    const auto& receipt = *slot.receipt;
    const auto& result = receipt.outcome;
    out << receipt.choice << ' '
        << (receipt.cardIndex ? static_cast<int>(*receipt.cardIndex) : -1) << ' '
        << result.hpChange << ' '
        << (result.addedCard ? static_cast<int>(*result.addedCard) : -1) << ' '
        << (result.removedCard ? static_cast<int>(result.removedCard->card) : -1) << ' '
        << (result.removedCard && result.removedCard->upgraded ? 1 : 0) << ' '
        << (result.relic ? static_cast<int>(*result.relic) : -1) << '\n';
  }
  return out.str();
}

std::optional<EventState> decodeEventState(std::string_view payload) {
  std::istringstream in{std::string(payload)};
  in.imbue(std::locale::classic());
  EventState state{};
  std::string seed;
  if (!(in >> seed)) return std::nullopt;
  const auto* end = seed.data() + seed.size();
  const auto parsed = std::from_chars(seed.data(), end, state.seed);
  if (parsed.ec != std::errc{} || parsed.ptr != end) return std::nullopt;

  for (auto& slot : state.slots) {
    int event, choice;
    if (!(in >> event >> choice) || event < -1 || choice < -1) return std::nullopt;
    if (event >= 0) slot.event = static_cast<EventId>(event);
    if (choice == -1) continue;

    int index, hp, added, removed, upgraded, relic;
    if (!(in >> index >> hp >> added >> removed >> upgraded >> relic) ||
        index < -1 || added < -1 || removed < -1 || relic < -1 ||
        (upgraded != 0 && upgraded != 1) || (removed == -1 && upgraded == 1))
      return std::nullopt;
    EventReceipt receipt{static_cast<std::size_t>(choice), std::nullopt, {}};
    if (index >= 0) receipt.cardIndex = static_cast<std::size_t>(index);
    receipt.outcome.hpChange = hp;
    if (added >= 0) receipt.outcome.addedCard = static_cast<Card>(added);
    if (removed >= 0) receipt.outcome.removedCard = CardInstance(static_cast<Card>(removed), upgraded == 1);
    if (relic >= 0) receipt.outcome.relic = static_cast<Relic>(relic);
    slot.receipt = receipt;
  }
  if (!(in >> std::ws).eof() || !EventManager::restore(state)) return std::nullopt;
  return state;
}

std::string encodeRunEvents(const RunEventState& state) {
  auto serialized = encodeEventState(state.events);
  std::replace(serialized.begin(), serialized.end(), '\n', ' ');
  const auto target = [](const std::optional<std::size_t>& id) {
    return id ? std::to_string(*id) : std::string("-1");
  };
  return target(state.targets[0]) + ' ' + target(state.targets[1]) + ' ' + serialized;
}

std::optional<RunEventState> decodeRunEvents(std::string_view line) {
  std::istringstream in{std::string(line)};
  in.imbue(std::locale::classic());
  std::array<std::optional<std::size_t>, 2> targets{};
  for (auto& target : targets) {
    int id;
    if (!(in >> id) || id < -1 || id > 17) return std::nullopt;
    if (id >= 0) target = static_cast<std::size_t>(id);
  }
  std::string payload;
  if (!std::getline(in, payload)) return std::nullopt;
  const auto events = decodeEventState(payload);
  if (!events) return std::nullopt;
  return RunEventState{*events, targets};
}
}  // namespace deckbuilder::expansion::events
