#pragma once

#include "Statistics/AdventureSession.h"

namespace deckbuilder::personal {
using persistence::FileStatus;

void begin(const std::shared_ptr<AdventureRun>& run);
FileStatus save(const std::shared_ptr<AdventureRun>& run);
statistics::CheckpointRead readSave();
void resume(const std::shared_ptr<AdventureRun>& run,
            statistics::AdventureSession session);

void recordBattle(const std::shared_ptr<AdventureRun>& run,
                  const statistics::BattleSummary& battle);
bool historyPending(const std::shared_ptr<AdventureRun>& run);
FileStatus retryHistory(const std::shared_ptr<AdventureRun>& run);

struct HistoryList {
  FileStatus status;
  std::vector<statistics::AdventureHistory> entries;
  std::size_t unreadable = 0;
};
HistoryList readHistory();
}  // namespace deckbuilder::personal
