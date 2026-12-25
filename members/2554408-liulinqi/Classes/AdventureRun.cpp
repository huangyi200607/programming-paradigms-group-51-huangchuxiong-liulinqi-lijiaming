#include "AdventureRun.h"
#include <cstdlib>
#include <algorithm>

namespace deckbuilder {
AdventureRun::AdventureRun(Hero selection, Difficulty difficulty,
                           std::optional<std::uint64_t> eventSeed)
    : hero_(selection),
      difficulty_(difficulty),
      hp_(ContentCatalog::heroMaxHp(selection, difficulty)) {
  if (eventSeed) eventState_ = expansion::events::RunEventState{{*eventSeed}, {}};
}

bool AdventureRun::canStart(Encounter encounter) const {
  if (phase_ != Phase::Map || hp_ == 0) return false;

  switch (completedCount_) {
    case 0:
      return encounter == Encounter::Normal;
    case 1:
      return encounter == Encounter::Elite || encounter == Encounter::Infection;
    case 2:
      return encounter == Encounter::Boss;
    default:
      return false;
  }
}

bool AdventureRun::hasCleared(Encounter encounter) const {
  const auto end = completed_.begin() + completedCount_;
  return std::find(completed_.begin(), end, encounter) != end;
}

bool AdventureRun::startBattle(Encounter encounter) {
  if (!canStart(encounter)) return false;
  active_ = encounter;
  phase_ = Phase::Battle;
  return true;
}

bool AdventureRun::retreat(Encounter encounter) {
  if (phase_ != Phase::Battle || encounter != active_ || hp_ == 0) return false;
  phase_ = Phase::Map;
  return true;
}

bool AdventureRun::resolveBattle(Encounter encounter, bool won) {
  if (phase_ != Phase::Battle || encounter != active_ || (won && hp_ == 0))
    return false;

  if (won && ContentCatalog::difficulty(difficulty_).healsAfterVictory)
    hp_ = maxHp();
  if (!won) {
    phase_ = Phase::Defeat;
  } else if (active_ == Encounter::Boss) {
    recordVictory();
    phase_ = Phase::Victory;
  } else {
    phase_ = Phase::Reward;
  }
  return true;
}

bool AdventureRun::claimReward(Card choice) {
  if (phase_ != Phase::Reward) return false;
  const auto choices = ContentCatalog::rewardCards(hero_, active_, difficulty_);
  if (std::find(choices.begin(), choices.end(), choice) == choices.end())
    return false;

  rewards_.push_back(choice);
  return skipReward();
}

bool AdventureRun::skipReward() {
  if (phase_ != Phase::Reward) return false;
  recordVictory();
  phase_ = Phase::Map;
  return true;
}

bool AdventureRun::canResupply() const {
  return !resupplied_ && canStart(Encounter::Boss);
}

Card AdventureRun::branchSupply() const {
  if (hero_ == Hero::Guard)
    return hasCleared(Encounter::Elite) ? Card::ShieldBash : Card::WarCry;
  return hasCleared(Encounter::Elite) ? Card::SmokeScreen : Card::Catalyst;
}

bool AdventureRun::restAtCamp() {
  if (!canResupply() || campHeal() <= 0 || hp_ == maxHp()) return false;
  hp_ = std::min(maxHp(), hp_ + campHeal());
  resupplied_ = true;
  return true;
}

bool AdventureRun::takeCampCard() {
  if (!canResupply()) return false;
  rewards_.push_back(branchSupply());
  resupplied_ = true;
  return true;
}

void AdventureRun::takeDamage(int amount) {
  if (phase_ == Phase::Battle && amount > 0) hp_ = std::max(0, hp_ - amount);
}

void AdventureRun::setBattleHealth(int hp) {
  if (phase_ == Phase::Battle) hp_ = std::clamp(hp, 0, maxHp());
}

unsigned AdventureRun::openingHandSize() const {
  return rewards_.empty() ? BaseHandSize : BaseHandSize + 1;
}

std::vector<Card> AdventureRun::battleDeck() const {
  const auto entries = expansion::events::buildDeck(
      hero_, rewards_, eventState_ ? &*eventState_ : nullptr);
  std::vector<Card> deck;
  for (const auto& entry : entries.value()) deck.push_back(entry.card);
  return deck;
}

void AdventureRun::recordVictory() {
  completed_[completedCount_] = active_;
  ++completedCount_;
}

// ================== 以下为联机冒险层同步新增 ==================

std::map<std::string, std::string> AdventureRun::exportState() const {
  std::map<std::string, std::string> s;
  s["HERO"] = std::to_string(static_cast<int>(hero_));
  s["DIFF"] = std::to_string(static_cast<int>(difficulty_));
  s["HP"] = std::to_string(hp_);
  s["PHASE"] = std::to_string(static_cast<int>(phase_));
  s["ACTIVE"] = std::to_string(static_cast<int>(active_));
  s["COMPLETED_COUNT"] = std::to_string(completedCount_);
  for (int i = 0; i < 3; ++i) {
    s["COMPLETED_" + std::to_string(i)] =
        std::to_string(static_cast<int>(
            completed_[static_cast<std::size_t>(i)]));
  }
  s["RESUPPLIED"] = resupplied_ ? "1" : "0";

  {
    std::string rewards;
    for (std::size_t i = 0; i < rewards_.size(); ++i) {
      if (i) rewards += ",";
      rewards += std::to_string(static_cast<int>(rewards_[i]));
    }
    s["REWARDS"] = rewards;
  }

  s["UPGRADED"] =
      upgradedDeckIndex_ ? std::to_string(*upgradedDeckIndex_) : "";

  // 事件状态会影响 battleDeck()，所以也要同步，否则 Guest 战斗时牌组会不一致。
  if (eventState_) {
    s["EVENT_PRESENT"] = "1";
    s["EV_SEED"] = std::to_string(eventState_->events.seed);
    for (int i = 0; i < 2; ++i) {
      const std::string p = "EV_" + std::to_string(i) + "_";
      const auto& slot =
          eventState_->events.slots[static_cast<std::size_t>(i)];
      s[p + "EVENT"] =
          slot.event ? std::to_string(static_cast<int>(*slot.event)) : "";
      s[p + "RECEIPT"] = slot.receipt ? "1" : "0";
      if (slot.receipt) {
        const auto& r = *slot.receipt;
        s[p + "CHOICE"] = std::to_string(r.choice);
        s[p + "CARDIDX"] =
            r.cardIndex ? std::to_string(*r.cardIndex) : "";
        s[p + "HPCHANGE"] = std::to_string(r.outcome.hpChange);
        s[p + "ADDED"] =
            r.outcome.addedCard
                ? std::to_string(static_cast<int>(*r.outcome.addedCard))
                : "";
        s[p + "REMOVED"] =
            r.outcome.removedCard
                ? (std::to_string(
                       static_cast<int>(r.outcome.removedCard->card)) +
                   ":" + (r.outcome.removedCard->upgraded ? "1" : "0"))
                : "";
        s[p + "RELIC"] =
            r.outcome.relic
                ? std::to_string(static_cast<int>(*r.outcome.relic))
                : "";
      }
      const auto& target =
          eventState_->targets[static_cast<std::size_t>(i)];
      s[p + "TARGET"] = target ? std::to_string(*target) : "";
    }
  } else {
    s["EVENT_PRESENT"] = "0";
  }
  return s;
}

bool AdventureRun::importState(
    const std::map<std::string, std::string>& s, bool sharedOnly) {
  auto getStr = [&](const std::string& key) -> std::string {
    const auto it = s.find(key);
    return it == s.end() ? "" : it->second;
  };
  auto getInt = [&](const std::string& key, int fallback = 0) -> int {
    const auto value = getStr(key);
    return value.empty() ? fallback : std::atoi(value.c_str());
  };

  if (!sharedOnly) {
    hero_ = static_cast<Hero>(getInt("HERO", static_cast<int>(Hero::Guard)));
    difficulty_ = static_cast<Difficulty>(
        getInt("DIFF", static_cast<int>(Difficulty::Standard)));
    hp_ = getInt("HP", ContentCatalog::heroMaxHp(hero_, difficulty_));
    resupplied_ = getInt("RESUPPLIED", 0) != 0;

    rewards_.clear();
    {
      const auto rewards = getStr("REWARDS");
      std::size_t start = 0;
      while (start <= rewards.size()) {
        const auto end = rewards.find(',', start);
        const auto token =
            rewards.substr(start, end == std::string::npos
                                      ? std::string::npos
                                      : end - start);
        if (!token.empty())
          rewards_.push_back(static_cast<Card>(std::atoi(token.c_str())));
        if (end == std::string::npos) break;
        start = end + 1;
      }
    }

    upgradedDeckIndex_.reset();
    const auto upgraded = getStr("UPGRADED");
    if (!upgraded.empty())
      upgradedDeckIndex_ =
          static_cast<std::size_t>(std::atoi(upgraded.c_str()));

    if (getInt("EVENT_PRESENT", 0) != 0) {
      expansion::events::RunEventState ev;
      ev.events.seed =
          std::strtoull(getStr("EV_SEED").c_str(), nullptr, 10);
      for (int i = 0; i < 2; ++i) {
        const std::string p = "EV_" + std::to_string(i) + "_";
        auto& slot = ev.events.slots[static_cast<std::size_t>(i)];
        const auto evStr = getStr(p + "EVENT");
        if (!evStr.empty())
          slot.event = static_cast<expansion::events::EventId>(
              std::atoi(evStr.c_str()));
        if (getInt(p + "RECEIPT", 0) != 0) {
          expansion::events::EventReceipt r;
          r.choice = static_cast<std::size_t>(getInt(p + "CHOICE", 0));
          const auto ci = getStr(p + "CARDIDX");
          if (!ci.empty())
            r.cardIndex =
                static_cast<std::size_t>(std::atoi(ci.c_str()));
          r.outcome.hpChange = getInt(p + "HPCHANGE", 0);
          const auto added = getStr(p + "ADDED");
          if (!added.empty())
            r.outcome.addedCard =
                static_cast<Card>(std::atoi(added.c_str()));
          const auto removed = getStr(p + "REMOVED");
          if (!removed.empty()) {
            const auto colon = removed.find(':');
            if (colon != std::string::npos) {
              r.outcome.removedCard = expansion::CardInstance{
                  static_cast<Card>(
                      std::atoi(removed.substr(0, colon).c_str())),
                  removed.substr(colon + 1) != "0"};
            }
          }
          const auto relic = getStr(p + "RELIC");
          if (!relic.empty())
            r.outcome.relic =
                static_cast<Relic>(std::atoi(relic.c_str()));
          slot.receipt = r;
        }
        const auto target = getStr(p + "TARGET");
        if (!target.empty())
          ev.targets[static_cast<std::size_t>(i)] =
              static_cast<std::size_t>(std::atoi(target.c_str()));
      }
      eventState_ = ev;
    } else {
      eventState_.reset();
    }
  }

  // 共享字段始终导入
  phase_ = static_cast<Phase>(getInt("PHASE", 0));
  active_ = static_cast<Encounter>(getInt("ACTIVE", 0));
  completedCount_ = getInt("COMPLETED_COUNT", 0);
  for (int i = 0; i < 3; ++i) {
    completed_[static_cast<std::size_t>(i)] = static_cast<Encounter>(
        getInt("COMPLETED_" + std::to_string(i), 0));
  }

  return true;
}

}  // namespace deckbuilder