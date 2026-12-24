#pragma once

#include "AdventureHistory.h"
#include "Persistence/AdventureSave.h"

namespace deckbuilder::statistics {
class AdventureSession {
 public:
  AdventureSession(Hero hero, Difficulty difficulty);

  bool record(const BattleSummary& battle);
  const AdventureHistory& history() const { return history_; }

  bool matches(const persistence::MapSnapshot& snapshot) const;

 private:
  AdventureHistory history_;
};

struct CheckpointRead {
  persistence::FileStatus status;
  std::shared_ptr<AdventureRun> run;
  std::optional<AdventureSession> session;
};

persistence::FileStatus saveCheckpoint(const std::filesystem::path& path,
                                       const AdventureRun& run,
                                       const AdventureSession& session);
CheckpointRead loadCheckpoint(const std::filesystem::path& path);
}  // namespace deckbuilder::statistics
