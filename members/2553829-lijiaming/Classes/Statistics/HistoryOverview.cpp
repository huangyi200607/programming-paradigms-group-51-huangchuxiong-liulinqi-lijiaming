#include "HistoryOverview.h"

#include <cmath>

namespace deckbuilder::statistics {
std::optional<int> RunTotals::clearPercent() const {
  if (completed == 0) return std::nullopt;
  return static_cast<int>(std::lround(
      100.0 * static_cast<double>(cleared) / static_cast<double>(completed)));
}

HistoryOverview summarizeHistory(const std::vector<AdventureHistory>& entries,
                                 const HistoryFilter& filter) {
  HistoryOverview result;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& entry = entries[i];
    if ((filter.hero && entry.hero != *filter.hero) ||
        (filter.difficulty && entry.difficulty != *filter.difficulty) ||
        !validHistory(entry))
      continue;

    const bool cleared = entry.battles.back().won;
    result.matchingEntries.push_back(i);
    ++result.overall.completed;
    if (cleared) ++result.overall.cleared;

    if (entry.battles.size() == 1) {
      ++result.beforeBranch;
      continue;
    }
    auto& route = entry.battles[1].encounter == Encounter::Elite
                      ? result.elite
                      : result.infection;
    ++route.completed;
    if (cleared) ++route.cleared;
  }
  return result;
}
}  // namespace deckbuilder::statistics
