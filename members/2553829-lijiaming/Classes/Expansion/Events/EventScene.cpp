#include "EventScene.h"

#include <chrono>
#include <new>
#include <string>
#include <utility>

#include "AdventureArt.h"
#include "BoardUi.h"
#include "CardView.h"
#include "MainMenuScene.h"
#include "MenuControls.h"
#include "base/CCEventDispatcher.h"
#include "base/CCEventListenerKeyboard.h"

namespace deckbuilder::expansion::events {
namespace {
const char* reason(ChoiceStatus status) {
  switch (status) {
    case ChoiceStatus::Ok: return "";
    case ChoiceStatus::CardRequired: return "请先选择左侧的一张牌";
    case ChoiceStatus::InvalidCard: return "这张牌不可选择";
    case ChoiceStatus::DeckLimit: return "牌组数量已达限制";
    case ChoiceStatus::LowHealth: return "生命不足";
    case ChoiceStatus::NoRelic: return "已经拥有所有遗物";
    case ChoiceStatus::NoOutcome: return "当前没有可执行的结果";
    default: return "当前无法执行";
  }
}

std::string resultText(const EventOutcome& outcome, Difficulty difficulty) {
  std::string text;
  if (outcome.hpChange > 0) text += "恢复 " + std::to_string(outcome.hpChange) + " 点生命\n";
  if (outcome.hpChange < 0) text += "失去 " + std::to_string(-outcome.hpChange) + " 点生命\n";
  if (outcome.removedCard) text += "移出 " + displayName(*outcome.removedCard) + "\n";
  if (outcome.addedCard) text += "获得卡牌 " + std::string(cardInfo(*outcome.addedCard).name) + "\n";
  if (outcome.relic)
    text += "获得遗物 " + std::string(ContentCatalog::relicInfo(*outcome.relic, difficulty).name) + "\n";
  if (text.empty()) return "冒险状态未发生变化。";
  text.pop_back();
  return text;
}
}  // namespace

EventScene* EventScene::createScene(const std::shared_ptr<AdventureRun>& run, std::size_t node) {
  auto* scene = new (std::nothrow) EventScene;
  if (!scene) return nullptr;
  scene->run_ = run;
  scene->node_ = node;
  if (!scene->init()) {
    delete scene;
    return nullptr;
  }
  scene->autorelease();
  return scene;
}

bool EventScene::init() {
  if (!Scene::init()) return false;
  const auto seed = static_cast<std::uint64_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
  if (!run_->openEvent(node_, seed)) return false;
  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode key, cocos2d::Event*) {
    if (pending_) return;
    using Key = cocos2d::EventKeyboard::KeyCode;
    switch (key) {
      case Key::KEY_ESCAPE: defer([this] { returnToMap(); }); break;
      case Key::KEY_LEFT_ARROW:
      case Key::KEY_UP_ARROW:
      case Key::KEY_BACK_TAB: moveFocus(-1); break;
      case Key::KEY_RIGHT_ARROW:
      case Key::KEY_DOWN_ARROW:
      case Key::KEY_TAB: moveFocus(1); break;
      case Key::KEY_ENTER:
      case Key::KEY_RETURN:
      case Key::KEY_KP_ENTER:
      case Key::KEY_SPACE:
        if (focus_ >= 0) controls_[static_cast<std::size_t>(focus_)]->activate();
        break;
      default: break;
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);
  render();
  return true;
}

void EventScene::defer(std::function<void()> action) {
  if (pending_) return;
  pending_ = true;
  scheduleOnce([this, action = std::move(action)](float) {
    pending_ = false;
    action();
  }, 0, "event-scene-action");
}

void EventScene::moveFocus(int direction) {
  if (controls_.empty()) return;
  const int count = static_cast<int>(controls_.size());
  if (focus_ >= 0) controls_[static_cast<std::size_t>(focus_)]->setKeyboardFocus(false);
  else focus_ = direction > 0 ? -1 : 0;
  focus_ = (focus_ + direction + count) % count;
  controls_[static_cast<std::size_t>(focus_)]->setKeyboardFocus(true);
}

void EventScene::addButton(cocos2d::Node* root, ui::Box box, const std::string& title,
                           std::function<void()> action, const ui::ControlLook& look) {
  auto* item = ui::ActionItem::attach(root, box, title, [this, action = std::move(action)] {
    defer(action);
  }, look);
  if (item && look.enabled) controls_.push_back(item);
}

void EventScene::returnToMap() {
  MainMenuScene::showMap(run_);
}

void EventScene::render() {
  controls_.clear();
  focus_ = -1;
  removeAllChildren();
  const auto* slot = run_->eventSlot(node_);
  if (!slot) return;
  const auto& event = *findEvent(*slot->event);
  auto* root = ui::board(this, event.illustration, 94);
  ui::plate(root, {109, 61, 1062, 600}, ui::Panel, ui::Bronze, 14);
  ui::text(root, event.name, 640, 115, 38, ui::Gold, true);
  ui::text(root, "生命 " + std::to_string(run_->hp()) + " / " + std::to_string(run_->maxHp()),
           974, 115, 20, ui::Jade, true);

  const bool needsCard = !slot->receipt && event.choices.front().effect.needsCard();
  if (needsCard) {
    ui::text(root, "选择牌组中的一张牌", 363, 177, 21, ui::Gold, true);
    const auto deck = run_->battleDeck();
    for (std::size_t i = 0; i < deck.size(); ++i) {
      const float x = 155.0f + 222.0f * static_cast<float>(i % 2);
      const float y = 212.0f + 54.0f * static_cast<float>(i / 2);
      const auto label = std::to_string(i + 1) + " · " +
                         displayName({deck[i], run_->upgradedDeckIndex() == i});
      addButton(root, {x, y, 206, 46}, label, [this, i] {
        selected_ = i;
        render();
      }, {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", selected_ == i, true, 18});
    }
  } else {
    ui::artwork(root, event.illustration, {153, 173, 434, 364});
  }
  ui::boxedLabel(root, event.description, {629, 172, 459, 108}, 23, ui::Ink, false, true);

  if (slot->receipt) {
    const auto& receipt = *slot->receipt;
    ui::text(root, "已选择 · " + std::string(event.choices[receipt.choice].label),
             634, 292, 19, ui::Gold);
    ui::boxedLabel(root, resultText(receipt.outcome, run_->difficulty()),
                   {629, 326, 459, 173}, 23, ui::Jade, false, true);
  } else {
    for (std::size_t i = 0; i < event.choices.size(); ++i) {
      const auto& choice = event.choices[i];
      const auto target = choice.effect.needsCard() ? selected_ : std::nullopt;
      const auto status = run_->checkEventChoice(node_, i, target);
      addButton(root, {629, 296.0f + 76.0f * static_cast<float>(i), 470, 65},
                choice.label, [this, i, target] {
                  run_->chooseEvent(node_, i, target);
                  render();
                }, {i == 0 ? ui::ControlStyle::Primary : ui::ControlStyle::Secondary,
                    ui::Gold, nullptr, reason(status), false, status == ChoiceStatus::Ok, 19});
    }
  }

  addButton(root, {861, 580, 238, 51}, "返回冒险地图",
            [this] { returnToMap(); }, {ui::ControlStyle::Secondary});
}
}  // namespace deckbuilder::expansion::events
