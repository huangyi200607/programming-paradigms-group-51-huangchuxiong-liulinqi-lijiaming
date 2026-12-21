#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "2d/CCScene.h"
#include "RunState.h"

namespace deckbuilder {
namespace ui {
struct Box;
struct ControlLook;
class ActionItem;
}  // namespace ui

class MainMenuScene final : public cocos2d::Scene {
 public:
  static MainMenuScene* createScene();
  static void showHome(const std::shared_ptr<RunState>& run);
  static void showMap(const std::shared_ptr<RunState>& run);
  static void showResult(const std::shared_ptr<RunState>& run);
  bool init() override;
  CREATE_FUNC(MainMenuScene);

 private:
  enum class Page {
    Menu,
    Heroes,
    DifficultyGuide,
    Map,
    Rules,
    Lobby,
    Reward,
    Victory,
    Defeat,
    Quit,
    Restart
  };
  static MainMenuScene* createPage(Page page,
                                   const std::shared_ptr<RunState>& run);
  void navigate(Page page);
  void render();
  void menu(cocos2d::Node* root);
  void heroes(cocos2d::Node* root);
  void difficultyGuide(cocos2d::Node* root);
  void map(cocos2d::Node* root);
  void rules(cocos2d::Node* root);
  void lobby(cocos2d::Node* root);
  void reward(cocos2d::Node* root);
  void confirmation(cocos2d::Node* root);
  void startBattle(Encounter encounter, bool preview = false);
  void focusNext(int direction);
  void confirmFocus();
  void back();
  bool hasRun() const;
  void beginRun();
  ui::ActionItem* control(cocos2d::Node* root, ui::Box box,
                          const std::string& title,
                          std::function<void()> action,
                          const ui::ControlLook& look,
                          bool defaultAction = false);

  Page page_ = Page::Menu;
  Hero hero_ = Hero::Guard;
  Difficulty difficulty_ = Difficulty::Standard;
  bool previewReady_ = false;
  bool navigationPending_ = false;
  bool showRules_ = false;
  bool codexAlchemist_ = false;
  int codexFilter_ = 0;
  int focused_ = -1;
  bool keyboardMode_ = false;
  ui::ActionItem* defaultAction_ = nullptr;
  std::vector<ui::ActionItem*> controls_;
  std::shared_ptr<RunState> run_;
};
}  // namespace deckbuilder
