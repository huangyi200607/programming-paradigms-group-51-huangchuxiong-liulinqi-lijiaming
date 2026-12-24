#pragma once

#include <cstddef>

#include "AdventureHistory.h"

namespace deckbuilder::statistics {
struct HistoryFilter {
  std::optional<Hero> hero;
  std::optional<Difficulty> difficulty;
};

struct RunTotals {
  std::size_t completed = 0;
  std::size_t cleared = 0;

  std::optional<int> clearPercent() const;
};

struct HistoryOverview {
  RunTotals overall;
  RunTotals elite;
  RunTotals infection;
  std::size_t beforeBranch = 0;
  std::vector<std::size_t> matchingEntries;
};

HistoryOverview summarizeHistory(const std::vector<AdventureHistory>& entries,
                                 const HistoryFilter& filter);
}  // namespace deckbuilder::statistics
