#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "2d/CCScene.h"
#include "AdventureRun.h"

namespace deckbuilder {
namespace ui {
class ActionItem;
struct Box;
struct ControlLook;
}

namespace expansion::events {
class EventScene final : public cocos2d::Scene {
 public:
  static EventScene* createScene(const std::shared_ptr<AdventureRun>& run, std::size_t node);

 private:
  bool init() override;
  void render();
  void returnToMap();
  void moveFocus(int direction);
  void defer(std::function<void()> action);
  void addButton(cocos2d::Node* root, ui::Box box, const std::string& title,
                 std::function<void()> action, const ui::ControlLook& look);

  std::shared_ptr<AdventureRun> run_;
  std::size_t node_ = 0;
  std::optional<std::size_t> selected_;
  std::vector<ui::ActionItem*> controls_;
  int focus_ = -1;
  bool pending_ = false;
};
}  // namespace expansion::events
}  // namespace deckbuilder
