#include "AdventureSave.h"

#include <algorithm>
#include <locale>
#include <sstream>
#include <utility>

#include "Expansion/Persistence/EventStateCodec.h"

namespace deckbuilder::persistence {
namespace events = expansion::events;
namespace {
constexpr char SaveKind[] = "DeckBuilderMap";

bool validRewards(const MapSnapshot& snapshot, std::size_t stage,
                  std::size_t nextCard) {
  if (stage == snapshot.cleared.size()) {
    if (nextCard == snapshot.rewards.size()) {
      if (snapshot.upgradedDeckIndex) return true;
      const int heal = ContentCatalog::difficulty(snapshot.difficulty).campHeal;
      const int maxHp = ContentCatalog::heroMaxHp(snapshot.hero, snapshot.difficulty);
      return !snapshot.campUsed ||
             (heal > 0 && (snapshot.active == Encounter::Boss ||
                           snapshot.hp >= std::min(maxHp, 1 + heal)));
    }
    if (!snapshot.campUsed || snapshot.upgradedDeckIndex ||
        nextCard + 1 != snapshot.rewards.size())
      return false;
    const bool elite = snapshot.cleared.back() == Encounter::Elite;
    const Card supply = snapshot.hero == Hero::Guard
                            ? (elite ? Card::ShieldBash : Card::WarCry)
                            : (elite ? Card::SmokeScreen : Card::Catalyst);
    return snapshot.rewards[nextCard] == supply;
  }
  if (validRewards(snapshot, stage + 1, nextCard)) return true;
  if (nextCard == snapshot.rewards.size()) return false;
  const auto offered = ContentCatalog::rewardCards(
      snapshot.hero, snapshot.cleared[stage], snapshot.difficulty);
  return std::find(offered.begin(), offered.end(), snapshot.rewards[nextCard]) !=
             offered.end() &&
         validRewards(snapshot, stage + 1, nextCard + 1);
}
}  // namespace

std::optional<MapSnapshot> captureMap(const AdventureRun& run) {
  if (run.phase() != AdventureRun::Phase::Map) return std::nullopt;
  MapSnapshot snapshot{run.hero(), run.difficulty(), run.hp(),
                       run.activeEncounter(), {},
                       run.wins() == 2 && !run.canResupply(), run.rewards(),
                       run.upgradedDeckIndex(), run.eventState()};
  for (auto encounter : {Encounter::Normal, Encounter::Elite, Encounter::Infection}) {
    if (run.hasCleared(encounter)) snapshot.cleared.push_back(encounter);
  }
  if (!validMap(snapshot)) return std::nullopt;
  return snapshot;
}

bool validMap(const MapSnapshot& snapshot) {
  if ((snapshot.hero != Hero::Guard && snapshot.hero != Hero::Alchemist) ||
      snapshot.difficulty < Difficulty::Novice ||
      snapshot.difficulty > Difficulty::Hell || snapshot.hp <= 0 ||
      snapshot.hp > ContentCatalog::heroMaxHp(snapshot.hero, snapshot.difficulty))
    return false;
  const auto count = snapshot.cleared.size();
  if (count > 2 || (count != 2 && snapshot.campUsed) ||
      (count > 0 && snapshot.cleared.front() != Encounter::Normal))
    return false;
  const auto branch = [](Encounter encounter) {
    return encounter == Encounter::Elite || encounter == Encounter::Infection;
  };
  if (count == 0 && snapshot.active != Encounter::Normal) return false;
  if (count == 1 && snapshot.active != Encounter::Normal && !branch(snapshot.active))
    return false;
  if (count == 2 && (!branch(snapshot.cleared.back()) ||
                     (snapshot.active != snapshot.cleared.back() &&
                      snapshot.active != Encounter::Boss)))
    return false;
  if (!validRewards(snapshot, 0, 0)) return false;
  if (snapshot.eventState) {
    const auto& state = *snapshot.eventState;
    if (!events::EventManager::restore(state.events)) return false;
    for (std::size_t node = 0; node < state.events.slots.size(); ++node) {
      const auto& slot = state.events.slots[node];
      if (slot.event && count <= node) return false;
      if (slot.receipt && slot.receipt->outcome.relic) {
        const auto baseline = ContentCatalog::equippedRelics(snapshot.hero,
                                                              static_cast<int>(node + 1));
        if (std::find(baseline.begin(), baseline.end(), *slot.receipt->outcome.relic) !=
            baseline.end()) return false;
      }
    }
  }
  const auto deck = events::buildDeck(snapshot.hero, snapshot.rewards,
                                      snapshot.eventState ? &*snapshot.eventState : nullptr);
  if (!deck) return false;
  if (snapshot.upgradedDeckIndex &&
      (count != 2 || !snapshot.campUsed || snapshot.difficulty == Difficulty::Hell ||
       *snapshot.upgradedDeckIndex >= deck->size()))
    return false;
  return true;
}

std::string encodeMap(const MapSnapshot& snapshot) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << static_cast<int>(snapshot.hero) << ' '
      << static_cast<int>(snapshot.difficulty) << ' ' << snapshot.hp << ' '
      << static_cast<int>(snapshot.active) << ' ' << snapshot.campUsed << ' '
      << snapshot.cleared.size();
  for (auto encounter : snapshot.cleared) out << ' ' << static_cast<int>(encounter);
  out << ' ' << snapshot.rewards.size();
  for (auto card : snapshot.rewards) out << ' ' << static_cast<int>(card);
  out << ' ' << (snapshot.upgradedDeckIndex ? std::to_string(*snapshot.upgradedDeckIndex)
                                            : "-1");
  out << ' ' << (snapshot.eventState ? 1 : 0);
  if (snapshot.eventState) out << ' ' << events::encodeRunEvents(*snapshot.eventState);
  return out.str();
}

std::optional<MapSnapshot> decodeMap(std::string_view payload, unsigned version) {
  std::istringstream in{std::string(payload)};
  in.imbue(std::locale::classic());
  MapSnapshot value;
  int hero, difficulty, active, used, count;
  if (!(in >> hero >> difficulty >> value.hp >> active >> used >> count) ||
      (used != 0 && used != 1) || count < 0 || count > 2)
    return std::nullopt;
  value.hero = static_cast<Hero>(hero);
  value.difficulty = static_cast<Difficulty>(difficulty);
  value.active = static_cast<Encounter>(active);
  value.campUsed = used == 1;
  for (int i = 0; i < count; ++i) {
    int encounter;
    if (!(in >> encounter)) return std::nullopt;
    value.cleared.push_back(static_cast<Encounter>(encounter));
  }
  if (!(in >> count) || count < 0 || count > 3) return std::nullopt;
  for (int i = 0; i < count; ++i) {
    int card;
    if (!(in >> card)) return std::nullopt;
    value.rewards.push_back(static_cast<Card>(card));
  }
  if (version == 2 || version == 3) {
    int slot;
    if (!(in >> slot) || slot < -1) return std::nullopt;
    if (slot >= 0) value.upgradedDeckIndex = static_cast<std::size_t>(slot);
  } else if (version != 1) {
    return std::nullopt;
  }
  if (version == 3) {
    int hasEvents;
    if (!(in >> hasEvents) || (hasEvents != 0 && hasEvents != 1)) return std::nullopt;
    if (hasEvents == 1) {
      std::string eventLine;
      if (!std::getline(in, eventLine)) return std::nullopt;
      value.eventState = events::decodeRunEvents(eventLine);
      if (!value.eventState) return std::nullopt;
    }
  }
  if (!(in >> std::ws).eof() || !validMap(value)) return std::nullopt;
  return value;
}

FileStatus saveMap(const std::filesystem::path& path, const MapSnapshot& snapshot) {
  if (!validMap(snapshot)) return FileStatus::Corrupt;
  return writeRecord(path, SaveKind, encodeMap(snapshot), MapSaveVersion);
}

SaveRead loadMap(const std::filesystem::path& path) {
  const auto record = readRecord(path, SaveKind, MapSaveVersion);
  if (record.status != FileStatus::Ok) return {record.status, std::nullopt};
  auto snapshot = decodeMap(record.payload, record.version);
  return {snapshot ? FileStatus::Ok : FileStatus::Corrupt, std::move(snapshot)};
}
}  // namespace deckbuilder::persistence
