#include "AdventureSession.h"

#include <locale>
#include <sstream>
#include <utility>

namespace deckbuilder::statistics {
namespace {
using persistence::FileStatus;
constexpr char CheckpointKind[] = "DeckBuilderCheckpoint";
}

AdventureSession::AdventureSession(Hero hero, Difficulty difficulty)
    : history_{hero, difficulty, {}} {}

bool AdventureSession::record(const BattleSummary& battle) {
  if (validHistory(history_)) return false;
  history_.battles.push_back(battle);
  if (validBattleSequence(history_)) return true;
  history_.battles.pop_back();
  return false;
}

bool AdventureSession::matches(const persistence::MapSnapshot& snapshot) const {
  if (history_.hero != snapshot.hero || history_.difficulty != snapshot.difficulty ||
      history_.battles.size() != snapshot.cleared.size())
    return false;
  for (std::size_t i = 0; i < snapshot.cleared.size(); ++i)
    if (!history_.battles[i].won || history_.battles[i].encounter != snapshot.cleared[i])
      return false;
  return true;
}

FileStatus saveCheckpoint(const std::filesystem::path& path, const AdventureRun& run,
                          const AdventureSession& session) {
  const auto snapshot = persistence::captureMap(run);
  if (!snapshot || !session.matches(*snapshot)) return FileStatus::Corrupt;
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << persistence::encodeMap(*snapshot) << '\n';
  for (const auto& battle : session.history().battles) writeBattle(out, battle);
  return persistence::writeRecord(path, CheckpointKind, out.str(),
                                  persistence::MapSaveVersion);
}

CheckpointRead loadCheckpoint(const std::filesystem::path& path) {
  const auto record = persistence::readRecord(path, CheckpointKind,
                                               persistence::MapSaveVersion);
  if (record.status != FileStatus::Ok) return {record.status, {}, std::nullopt};
  const CheckpointRead corrupt{FileStatus::Corrupt, {}, std::nullopt};
  std::istringstream in(record.payload);
  in.imbue(std::locale::classic());
  std::string mapLine;
  if (!std::getline(in, mapLine)) return corrupt;
  const auto snapshot = persistence::decodeMap(mapLine, record.version);
  if (!snapshot) return corrupt;
  AdventureSession session(snapshot->hero, snapshot->difficulty);
  for (std::size_t i = 0; i < snapshot->cleared.size(); ++i) {
    BattleSummary battle{};
    if (!readBattle(in, battle) || !session.record(battle)) return corrupt;
  }
  if (!(in >> std::ws).eof() || !session.matches(*snapshot)) return corrupt;
  auto run = AdventureRun::restoreMap(*snapshot);
  if (!run) return corrupt;
  return {FileStatus::Ok, std::move(run), std::move(session)};
}
}  // namespace deckbuilder::statistics
