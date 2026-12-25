#pragma once

#include "AdventureRun.h"
#include "MenuControls.h"

namespace deckbuilder::expansion {
using UpgradeButton = std::function<void(ui::Box, const std::string&,
                                         std::function<void()>,
                                         const ui::ControlLook&)>;

void drawUpgradePanel(cocos2d::Node* root, const AdventureRun& run,
                      std::optional<std::size_t> selected, const UpgradeButton& button,
                      std::function<void(std::size_t)> select,
                      std::function<void()> confirm, std::function<void()> back);
}  // namespace deckbuilder::expansion
