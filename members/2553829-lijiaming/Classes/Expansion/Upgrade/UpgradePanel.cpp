#include "Expansion/Upgrade/UpgradePanel.h"

#include <utility>

#include "CardView.h"

namespace deckbuilder::expansion {
void drawUpgradePanel(cocos2d::Node* root, const AdventureRun& run,
                      std::optional<std::size_t> selected, const UpgradeButton& button,
                      std::function<void(std::size_t)> select,
                      std::function<void()> confirm, std::function<void()> back) {
  const auto deck = run.battleDeck();
  const bool hasSelection = selected && *selected < deck.size();
  const auto upgradedIndex = run.upgradedDeckIndex();
  ui::plate(root, {104, 55, 1072, 612}, ui::Panel, ui::Bronze, 14);
  ui::text(root, "营地强化", 640, 107, 37, ui::Gold, true);
  ui::text(root, "当前牌组", 146, 161, 23, ui::Ink);
  ui::text(root, "效果对比 · 中品", 890, 161, 23, ui::Ink, true);

  for (std::size_t index = 0; index < deck.size(); ++index) {
    const CardInstance card(deck[index], upgradedIndex == index);
    const bool eligible = run.canUpgradeAtCamp() && canUpgrade(card);
    const float x = 145.0f + 235.0f * static_cast<float>(index % 2);
    const float y = 200.0f + 66.0f * static_cast<float>(index / 2);
    button({x, y, 219, 53}, displayName(card), [select, index] { select(index); },
           {ui::ControlStyle::Secondary, ui::Gold, nullptr,
            card.upgraded ? "已强化" : eligible ? "可强化" : "不可强化",
            selected == index, eligible, 19});
  }

  if (hasSelection) {
    const auto card = deck[*selected];
    ui::text(root, "强化前", 788, 221, 19, ui::Muted, true);
    ui::text(root, "强化后", 992, 221, 19, ui::Gold, true);
    ui::cardFace(root, {707, 254, 162, 235}, card, run.hero(), false, true,
                 solo::Fortune::Middle, -1, true);
    ui::cardFace(root, {911, 254, 162, 235}, card, run.hero(), false, true,
                 solo::Fortune::Middle, -1, true, true);
  } else {
    ui::text(root, "请选择左侧一张牌", 890, 340, 24, ui::Muted, true);
  }

  ui::text(root, "确认强化会消耗本次营地机会。", 890, 522, 18, ui::Muted, true);
  const bool ready = hasSelection && run.canUpgradeAtCamp() &&
                     canUpgrade({deck[*selected], upgradedIndex == *selected});
  button({144, 592, 200, 51}, "返回营地", std::move(back),
         {ui::ControlStyle::Secondary});
  button({783, 592, 217, 51}, "确认强化", std::move(confirm),
         {ui::ControlStyle::Primary, ui::Gold, nullptr, "", false, ready, 22});
}
}  // namespace deckbuilder::expansion
