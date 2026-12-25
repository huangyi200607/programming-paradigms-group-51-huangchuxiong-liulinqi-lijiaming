#pragma once

#include "MenuControls.h"
#include "PersonalProgress.h"
#include "Statistics/HistoryOverview.h"

namespace deckbuilder::personal {
using PanelButton = std::function<void(ui::Box, const std::string&,
                                       std::function<void()>, bool)>;

void drawSavePanel(cocos2d::Node* root, bool loading, bool hasActiveRun,
                   const statistics::CheckpointRead& slot,
                   const std::string& notice, const PanelButton& button,
                   std::function<void()> confirm, std::function<void()> back);
void drawHistoryPanel(cocos2d::Node* root, const HistoryList& history,
                      statistics::HistoryFilter filter, std::size_t page,
                      const PanelButton& button,
                      std::function<void(std::size_t)> changePage,
                      std::function<void(statistics::HistoryFilter)> changeFilter,
                      std::function<void()> back);
const char* fileStatusText(FileStatus status);
}  // namespace deckbuilder::personal
