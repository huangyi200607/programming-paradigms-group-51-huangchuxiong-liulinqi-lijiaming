#pragma once

#include <optional>
#include <vector>

#include "AdventureRun.h"
#include "RecordFile.h"

namespace deckbuilder::persistence {
inline constexpr unsigned MapSaveVersion = 3;

struct MapSnapshot {
  Hero hero = Hero::Guard;
  Difficulty difficulty = Difficulty::Standard;
  int hp = 0;
  Encounter active = Encounter::Normal;
  std::vector<Encounter> cleared;
  bool campUsed = false;
  std::vector<Card> rewards;
  std::optional<std::size_t> upgradedDeckIndex;
  std::optional<expansion::events::RunEventState> eventState;
};

struct SaveRead {
  FileStatus status;
  std::optional<MapSnapshot> snapshot;
};

std::optional<MapSnapshot> captureMap(const AdventureRun& run);
bool validMap(const MapSnapshot& snapshot);
std::string encodeMap(const MapSnapshot& snapshot);
std::optional<MapSnapshot> decodeMap(std::string_view payload, unsigned version);
FileStatus saveMap(const std::filesystem::path& path, const MapSnapshot& snapshot);
SaveRead loadMap(const std::filesystem::path& path);
}  // namespace deckbuilder::persistence
