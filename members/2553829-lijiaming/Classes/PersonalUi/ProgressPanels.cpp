#include "ProgressPanels.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace deckbuilder::personal {
namespace {
template <typename Value, std::size_t Count>
std::optional<Value> nextFilter(std::optional<Value> current,
                                const std::array<Value, Count>& options) {
  if (!current) return options.front();
  const auto found = std::find(options.begin(), options.end(), *current);
  if (found == options.end() || std::next(found) == options.end())
    return std::nullopt;
  return *std::next(found);
}

std::string routeTotals(const char* name, const statistics::RunTotals& totals) {
  return std::string(name) + " " + std::to_string(totals.cleared) + " / " +
         std::to_string(totals.completed) + " 通关";
}
}  // namespace

const char* fileStatusText(FileStatus status) {
  switch (status) {
    case FileStatus::Ok: return "保存成功";
    case FileStatus::Missing: return "还没有存档";
    case FileStatus::UnsupportedVersion: return "存档版本不受支持";
    case FileStatus::Corrupt: return "存档损坏或进度数据无效";
    case FileStatus::IoError: return "无法访问本地文件";
  }
  return "存档操作失败";
}

void drawSavePanel(cocos2d::Node* root, bool loading, bool hasActiveRun,
                   const statistics::CheckpointRead& slot,
                   const std::string& notice, const PanelButton& button,
                   std::function<void()> confirm, std::function<void()> back) {
  ui::plate(root, {330, 152, 620, 410}, ui::Panel, ui::Bronze, 14);
  ui::text(root, loading ? "读取存档" : "保存进度", 640, 216, 35, ui::Gold, true);
  if (slot.run) {
    const auto& run = *slot.run;
    const auto detail = std::string(run.heroName()) + " · " +
                        ContentCatalog::difficulty(run.difficulty()).name +
                        " · 已完成 " + std::to_string(run.wins()) + " / 3 战";
    ui::text(root, detail, 640, 286, 23, ui::Ink, true);
    ui::text(root, "生命 " + std::to_string(run.hp()) + " / " +
                       std::to_string(run.maxHp()),
             640, 325, 20, ui::Muted, true);
  } else {
    ui::text(root, fileStatusText(slot.status), 640, 294, 23, ui::Muted, true);
  }
  if (loading && hasActiveRun && slot.run)
    ui::text(root, "读取会替换当前游玩中的进度。", 640, 376, 20, ui::Gold, true);
  if (!notice.empty()) ui::text(root, notice, 640, 418, 20, ui::Gold, true);

  button({390, 474, 200, 52}, "返回", std::move(back), true);
  const char* action = loading ? "继续存档"
                       : slot.status == FileStatus::Missing ? "保存到本地"
                                                           : "覆盖本地存档";
  button({690, 474, 200, 52}, action, std::move(confirm), !loading || bool(slot.run));
}

void drawHistoryPanel(cocos2d::Node* root, const HistoryList& history,
                      statistics::HistoryFilter filter, std::size_t page,
                      const PanelButton& button,
                      std::function<void(std::size_t)> changePage,
                      std::function<void(statistics::HistoryFilter)> changeFilter,
                      std::function<void()> back) {
  ui::plate(root, {165, 42, 950, 636}, ui::Panel, ui::Bronze, 14);
  ui::text(root, "冒险历史", 640, 88, 37, ui::Gold, true);

  const bool available = history.status == FileStatus::Ok;
  const bool canFilter = available && !history.entries.empty();
  const std::string heroLabel = filter.hero ? ContentCatalog::hero(*filter.hero).name : "全部";
  const std::string difficultyLabel =
      filter.difficulty ? ContentCatalog::difficulty(*filter.difficulty).name : "全部";
  button({239, 121, 378, 46}, "角色 · " + heroLabel + " ›",
         [filter, changeFilter]() mutable {
           constexpr std::array heroes{Hero::Guard, Hero::Alchemist};
           filter.hero = nextFilter(filter.hero, heroes);
           changeFilter(filter);
         }, canFilter);
  button({663, 121, 378, 46}, "难度 · " + difficultyLabel + " ›",
         [filter, changeFilter]() mutable {
           constexpr std::array levels{Difficulty::Novice, Difficulty::Standard,
                                      Difficulty::Nightmare, Difficulty::Hell};
           filter.difficulty = nextFilter(filter.difficulty, levels);
           changeFilter(filter);
         }, canFilter);

  const auto overview = statistics::summarizeHistory(history.entries, filter);
  const auto& matches = overview.matchingEntries;
  if (available) {
    const auto rate = overview.overall.clearPercent();
    ui::text(root, "已结算 " + std::to_string(overview.overall.completed) +
                       " 局   ·   通关 " + std::to_string(overview.overall.cleared) +
                       " 局   ·   通关率 " + (rate ? std::to_string(*rate) + "%" : "—"),
             640, 207, 24, ui::Ink, true);
    ui::text(root, routeTotals("精英路线", overview.elite) + "   ·   " +
                       routeTotals("感染路线", overview.infection) +
                       "   ·   分支前战败 " + std::to_string(overview.beforeBranch) + " 局",
             640, 250, 19, ui::Muted, true);
  }
  if (!available || matches.empty()) {
    const char* empty = !available ? "无法读取历史目录"
                       : history.entries.empty() ? "暂无可查看的冒险记录"
                                                 : "没有符合筛选条件的记录";
    ui::text(root, empty, 640, 414, 24, ui::Muted, true);
  } else {
    page = std::min(page, matches.size() - 1);
    const auto& entry = history.entries[matches[page]];
    const auto title = std::string(ContentCatalog::hero(entry.hero).name) +
                       " · " + ContentCatalog::difficulty(entry.difficulty).name +
                       (entry.battles.back().won ? " · 通关" : " · 战败");
    ui::text(root, title, 640, 312, 25, ui::Ink, true);
    float y = 366;
    for (const auto& battle : entry.battles) {
      ui::text(root, std::string(ContentCatalog::encounterName(battle.encounter)) +
                         (battle.won ? " · 胜利" : " · 失败") + " · 第 " +
                         std::to_string(battle.rounds) + " 回合 · 剩余生命 " +
                         std::to_string(battle.finalHp),
               258, y, 20, ui::Gold);
      ui::text(root, "出牌 " + std::to_string(battle.cardsPlayed) +
                         "   出牌伤害 " + std::to_string(battle.cardDamage) +
                         "   毒伤 " + std::to_string(battle.poisonDamage) +
                         "   承伤 " + std::to_string(battle.damageTaken) +
                         "   抵挡 " + std::to_string(battle.blocked) +
                         "   治疗 " + std::to_string(battle.healing),
               258, y + 28, 18, ui::Ink);
      y += 68;
    }
    if (entry.events) {
      std::string events;
      for (const auto& slot : entry.events->slots) {
        if (!slot.receipt) continue;
        if (!events.empty()) events += " · ";
        events += expansion::events::findEvent(*slot.event)->name;
      }
      if (!events.empty())
        ui::text(root, "已结算事件 · " + events, 258, 554, 18, ui::Jade);
    }
    button({239, 602, 165, 46}, "上一局", [changePage, page] {
      if (page > 0) changePage(page - 1);
    }, page > 0);
    button({415, 602, 165, 46}, "下一局", [changePage, page] { changePage(page + 1); },
           page + 1 < matches.size());
    ui::text(root, std::to_string(page + 1) + " / " +
                       std::to_string(matches.size()),
             650, 625, 20, ui::Muted, true);
  }
  if (history.unreadable)
    ui::text(root, std::to_string(history.unreadable) + " 条记录无法读取",
             258, 580, 16, ui::Muted);
  button({876, 602, 165, 46}, "返回", std::move(back), true);
}
}  // namespace deckbuilder::personal
