#include "PersonalProgress.h"

#include <algorithm>
#include <chrono>
#include <system_error>
#include <utility>

#include "platform/CCFileUtils.h"

namespace deckbuilder::personal {
namespace {
using statistics::AdventureSession;
std::weak_ptr<AdventureRun> activeRun;
std::optional<AdventureSession> activeSession;
bool pending = false;

std::filesystem::path dataDirectory() {
  const auto writable = cocos2d::FileUtils::getInstance()->getWritablePath();
  if (writable.empty()) return {};
  return std::filesystem::u8path(writable) / "DeckBuilderPersonal";
}

bool makeDirectory(const std::filesystem::path& directory) {
  if (directory.empty()) return false;
  std::error_code error;
  std::filesystem::create_directories(directory, error);
  return !error;
}
}  // namespace

void begin(const std::shared_ptr<AdventureRun>& run) {
  resume(run, AdventureSession(run->hero(), run->difficulty()));
}

void resume(const std::shared_ptr<AdventureRun>& run, AdventureSession session) {
  activeRun = run;
  activeSession = std::move(session);
  pending = false;
}

FileStatus save(const std::shared_ptr<AdventureRun>& run) {
  if (!run || activeRun.lock() != run || !activeSession) return FileStatus::Corrupt;
  const auto directory = dataDirectory();
  if (!makeDirectory(directory)) return FileStatus::IoError;
  return statistics::saveCheckpoint(directory / "adventure.save", *run, *activeSession);
}

statistics::CheckpointRead readSave() {
  const auto directory = dataDirectory();
  if (directory.empty()) return {FileStatus::IoError, {}, std::nullopt};
  return statistics::loadCheckpoint(directory / "adventure.save");
}

void recordBattle(const std::shared_ptr<AdventureRun>& run,
                  const statistics::BattleSummary& battle) {
  if (!run || activeRun.lock() != run || !activeSession || !activeSession->record(battle))
    return;
  if (statistics::validHistory(activeSession->history())) {
    pending = true;
    retryHistory(run);
  }
}

bool historyPending(const std::shared_ptr<AdventureRun>& run) {
  return run && activeRun.lock() == run && pending;
}

FileStatus retryHistory(const std::shared_ptr<AdventureRun>& run) {
  if (!historyPending(run)) return FileStatus::Missing;
  const auto directory = dataDirectory();
  if (directory.empty() || !makeDirectory(directory / "History"))
    return FileStatus::IoError;
  const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  for (int suffix = 0; suffix < 100; ++suffix) {
    const auto entry = directory / "History" /
                       (std::to_string(time) + "-" + std::to_string(100 + suffix));
    std::error_code error;
    if (!std::filesystem::create_directory(entry, error)) {
      if (error && error != std::errc::file_exists) return FileStatus::IoError;
      continue;
    }
    auto history = activeSession->history();
    if (const auto& events = run->eventState()) history.events = events->events;
    const auto result = statistics::saveHistory(entry / "run.history", history);
    if (result == FileStatus::Ok) pending = false;
    else std::filesystem::remove(entry, error);
    return result;
  }
  return FileStatus::IoError;
}

HistoryList readHistory() {
  const auto directory = dataDirectory();
  if (directory.empty()) return {FileStatus::IoError, {}, 0};
  const auto folder = directory / "History";
  std::error_code error;
  if (!std::filesystem::exists(folder, error))
    return {error ? FileStatus::IoError : FileStatus::Ok, {}, 0};
  std::vector<std::filesystem::path> paths;
  const std::filesystem::directory_iterator end;
  for (std::filesystem::directory_iterator it(folder, error); !error && it != end;
       it.increment(error)) {
    const bool isDirectory = it->is_directory(error);
    if (error) break;
    if (isDirectory) paths.push_back(it->path() / "run.history");
  }
  if (error) return {FileStatus::IoError, {}, 0};
  std::sort(paths.rbegin(), paths.rend());
  HistoryList result{FileStatus::Ok, {}, 0};
  for (const auto& path : paths) {
    auto loaded = statistics::loadHistory(path);
    if (loaded.history) result.entries.push_back(std::move(*loaded.history));
    else ++result.unreadable;
  }
  return result;
}
}  // namespace deckbuilder::personal
