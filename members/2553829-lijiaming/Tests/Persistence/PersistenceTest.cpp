#include <fstream>
#include <iostream>
#include <stdexcept>

#include "Persistence/AdventureSave.h"

using namespace deckbuilder;
using namespace deckbuilder::persistence;

namespace {
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void exerciseSave(const std::filesystem::path& path) {
  AdventureRun run(Hero::Guard, Difficulty::Nightmare);
  auto start = captureMap(run);
  require(start && saveMap(path, *start) == FileStatus::Ok, "initial save failed");
  require(run.startBattle(Encounter::Normal) && !captureMap(run),
          "a battle allowed a map save");
  run.takeDamage(7);
  require(run.resolveBattle(Encounter::Normal, true) && !captureMap(run),
          "a pending reward allowed a map save");
  const auto first = ContentCatalog::rewardCards(run.hero(), Encounter::Normal,
                                                 run.difficulty()).front();
  require(run.claimReward(first) && run.startBattle(Encounter::Elite) &&
              run.resolveBattle(Encounter::Elite, true) && run.skipReward() &&
              run.takeCampCard() && run.startBattle(Encounter::Boss) &&
              run.retreat(Encounter::Boss),
          "could not arrange a post-camp save");
  auto snapshot = captureMap(run);
  require(snapshot && snapshot->campUsed && snapshot->cleared.size() == 2 &&
              snapshot->active == Encounter::Boss && snapshot->rewards.size() == 2,
          "post-camp capture lost state");
  require(saveMap(path, *snapshot) == FileStatus::Ok, "replacement save failed");
  const auto loaded = loadMap(path);
  require(loaded.status == FileStatus::Ok && loaded.snapshot &&
              loaded.snapshot->hero == snapshot->hero &&
              loaded.snapshot->difficulty == snapshot->difficulty &&
              loaded.snapshot->hp == snapshot->hp &&
              loaded.snapshot->active == snapshot->active &&
              loaded.snapshot->cleared == snapshot->cleared &&
              loaded.snapshot->campUsed == snapshot->campUsed &&
              loaded.snapshot->rewards == snapshot->rewards,
          "map snapshot did not round trip");

  snapshot->hp = 0;
  require(saveMap(path, *snapshot) == FileStatus::Corrupt &&
              loadMap(path).status == FileStatus::Ok,
          "invalid state replaced the last good save");
  {
    std::ofstream out(path, std::ios::binary | std::ios::app);
    out << 'x';
  }
  require(loadMap(path).status == FileStatus::Corrupt, "trailing bytes accepted");
  {
    std::ofstream out(path, std::ios::binary);
    out << "DeckBuilderMap 1 1 123\n0";
  }
  require(loadMap(path).status == FileStatus::Corrupt, "bad CRC accepted");
  {
    std::ofstream out(path, std::ios::binary);
    out << "DeckBuilderMap 4 0 0\n";
  }
  require(loadMap(path).status == FileStatus::UnsupportedVersion,
          "future version accepted");
  require(writeRecord(path, "DeckBuilderMap", "0 0 20 0 1 0 0") == FileStatus::Ok &&
              loadMap(path).status == FileStatus::Corrupt,
          "semantically invalid camp state passed CRC and validation");
}
}  // namespace

int main() {
  const std::filesystem::path path = "PersistenceTest.save";
  try {
    std::filesystem::remove(path);
    require(loadMap(path).status == FileStatus::Missing, "missing save misreported");
    exerciseSave(path);
    std::filesystem::remove(path);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
