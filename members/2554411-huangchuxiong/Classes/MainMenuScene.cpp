#include "MainMenuScene.h"

#include <cstdlib>
#include <new>
#include <utility>

#include "2d/CCActionInstant.h"
#include "2d/CCActionInterval.h"
#include "AdventureArt.h"
#include "BattleScene.h"
#include "CardView.h"
#include "MenuControls.h"
#include "base/CCDirector.h"
#include "base/CCEventDispatcher.h"
#include "base/CCEventListenerKeyboard.h"
#include "base/CCEventListenerMouse.h"
#include "base/ccUtils.h"

namespace deckbuilder {
using namespace cocos2d;

MainMenuScene* MainMenuScene::createScene() {
  auto* scene = MainMenuScene::create();
#if defined(DECKBUILDER_COMBAT_REPLAY)
  if (scene) {
    if (const auto* path = std::getenv("DECKBUILDER_CAPTURE_GUIDE")) {
      scene->difficulty_ = Difficulty::Hell;
      scene->page_ = Page::DifficultyGuide;
      scene->render();
      scene->scheduleOnce(
          [output = std::string(path)](float) {
            cocos2d::utils::captureScreen(
                [](bool, const std::string&) {
                  Director::getInstance()->end();
                },
                output);
          },
          0.65f, "capture-guide");
    }
  }
#endif
  return scene;
}

bool MainMenuScene::init() {
  if (!Scene::init()) return false;
  auto* keyboard = EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](EventKeyboard::KeyCode key, Event*) {
    if (navigationPending_) return;
    using Key = EventKeyboard::KeyCode;
    switch (key) {
      case Key::KEY_UP_ARROW:
      case Key::KEY_LEFT_ARROW:
      case Key::KEY_BACK_TAB:
        focusNext(-1);
        break;
      case Key::KEY_TAB:
      case Key::KEY_DOWN_ARROW:
      case Key::KEY_RIGHT_ARROW:
        focusNext(1);
        break;
      case Key::KEY_ENTER:
      case Key::KEY_RETURN:
      case Key::KEY_KP_ENTER:
      case Key::KEY_SPACE:
        confirmFocus();
        break;
      case Key::KEY_ESCAPE:
        back();
        break;
      default:
        break;
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);
  auto* mouse = EventListenerMouse::create();
  mouse->onMouseDown = [this](EventMouse*) {
    if (focused_ >= 0) controls_[focused_]->setKeyboardFocus(false);
    focused_ = -1;
    keyboardMode_ = false;
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);
  render();
  return true;
}

MainMenuScene* MainMenuScene::createPage(Page page,
                                         const std::shared_ptr<RunState>& run) {
  auto* scene = new (std::nothrow) MainMenuScene();
  if (!scene) return nullptr;
  scene->page_ = page;
  scene->run_ = run;
  if (run) {
    scene->hero_ = run->hero();
    scene->difficulty_ = run->difficulty();
  }
  if (!scene->init()) {
    delete scene;
    return nullptr;
  }
  scene->autorelease();
  return scene;
}

void MainMenuScene::showHome(const std::shared_ptr<RunState>& run) {
  if (auto* scene = createPage(Page::Menu, run))
    Director::getInstance()->replaceScene(scene);
}

void MainMenuScene::showMap(const std::shared_ptr<RunState>& run) {
  if (auto* scene = createPage(Page::Map, run))
    Director::getInstance()->replaceScene(scene);
}

void MainMenuScene::showResult(const std::shared_ptr<RunState>& run) {
  Page page;
  switch (run->phase()) {
    case RunState::Phase::Reward:
      page = Page::Reward;
      break;
    case RunState::Phase::Victory:
      page = Page::Victory;
      break;
    case RunState::Phase::Defeat:
      page = Page::Defeat;
      break;
    default:
      return;
  }
  if (auto* scene = createPage(page, run))
    Director::getInstance()->replaceScene(scene);
}

ui::ActionItem* MainMenuScene::control(Node* root, ui::Box box,
                                       const std::string& title,
                                       std::function<void()> action,
                                       const ui::ControlLook& look,
                                       bool defaultAction) {
  auto* item = ui::ActionItem::attach(
      root, box, title,
      [this, action = std::move(action)] {
        if (!navigationPending_ && action) action();
      },
      look);
  if (item && look.enabled) {
    controls_.push_back(item);
    if (defaultAction) defaultAction_ = item;
  }
  return item;
}

void MainMenuScene::focusNext(int direction) {
  if (controls_.empty()) return;
  keyboardMode_ = true;
  const auto count = static_cast<int>(controls_.size());
  if (focused_ >= 0) {
    controls_[focused_]->setKeyboardFocus(false);
    focused_ = (focused_ + direction + count) % count;
  } else {
    focused_ = direction > 0 ? 0 : count - 1;
  }
  controls_[focused_]->setKeyboardFocus(true);
}

void MainMenuScene::confirmFocus() {
  if (controls_.empty()) return;
  keyboardMode_ = true;
  const auto target = focused_ >= 0 ? controls_[focused_] : defaultAction_;
  if (target) target->activate();
}

void MainMenuScene::back() {
  if (page_ == Page::Menu)
    navigate(Page::Quit);
  else if (page_ == Page::DifficultyGuide)
    navigate(Page::Heroes);
  else if (page_ != Page::Reward)
    navigate(Page::Menu);
}

bool MainMenuScene::hasRun() const {
  return run_ && run_->phase() == RunState::Phase::Map;
}

void MainMenuScene::beginRun() {
  if (navigationPending_) return;
  run_ = std::make_shared<RunState>(hero_, difficulty_);
  navigate(Page::Map);
}

void MainMenuScene::navigate(Page page) {
  if (navigationPending_) return;
  navigationPending_ = true;
  scheduleOnce(
      [this, page](float) {
        const bool changed = page_ != page;
        page_ = page;
        render();
        if (changed) {
          auto* curtain =
              LayerColor::create(Color4B(5, 9, 12, 158), ui::Width, ui::Height);
          addChild(curtain, 20);
          curtain->runAction(Sequence::create(FadeOut::create(0.24f),
                                              RemoveSelf::create(), nullptr));
        }
        navigationPending_ = false;
      },
      0, "page-transition");
}

void MainMenuScene::render() {
  controls_.clear();
  defaultAction_ = nullptr;
  focused_ = -1;
  removeAllChildren();
  const char* background = art::MainMenu;
  std::uint8_t dim = 28;
  switch (page_) {
    case Page::Menu:
    case Page::Quit:
    case Page::Restart:
      background = art::Observatory;
      dim = 0;
      break;
    case Page::Map:
      background = art::Route;
      break;
    case Page::DifficultyGuide:
      background = difficulty_ == Difficulty::Hell        ? art::BossBattle
                   : difficulty_ == Difficulty::Nightmare ? art::Battle
                   : difficulty_ == Difficulty::Novice    ? art::Route
                                                          : art::Observatory;
      dim = 105;
      break;
    case Page::Reward:
      background = art::Reward;
      break;
    case Page::Victory:
      background = art::BossBattle;
      break;
    default:
      break;
  }
  auto* root = ui::board(this, background, dim);
  switch (page_) {
    case Page::Menu:
      menu(root);
      break;
    case Page::Heroes:
      heroes(root);
      break;
    case Page::DifficultyGuide:
      difficultyGuide(root);
      break;
    case Page::Map:
      map(root);
      break;
    case Page::Rules:
      rules(root);
      break;
    case Page::Lobby:
      lobby(root);
      break;
    case Page::Reward:
      reward(root);
      break;
    case Page::Quit:
    case Page::Restart:
      confirmation(root);
      break;
    case Page::Victory:
      ui::plate(root, {190, 114, 900, 492}, ui::Panel, ui::Bronze, 15);
      ui::footing(root, 866, 545, 218, false);
      ui::artwork(root, art::heroFull(run_->hero()), {720, 142, 292, 405});
      ui::text(root, "首领战胜利", 254, 216, 58, ui::Gold);
      ui::text(root, "你已击败诅咒守卫，完成灰影回廊。", 258, 308, 23);
      ui::artwork(root, art::Health, {258, 361, 30, 30});
      ui::text(
          root,
          std::to_string(run_->hp()) + " / " + std::to_string(run_->maxHp()),
          301, 376, 22);
      ui::text(root,
               std::string(run_->hasCleared(Encounter::Elite) ? "精英路线"
                                                              : "毒雾路线") +
                   "  ·  获得 " + std::to_string(run_->rewards().size()) +
                   " 张卡",
               258, 422, 19, ui::Muted);
      control(
          root, {254, 467, 300, 60}, "返回主菜单",
          [this] { navigate(Page::Menu); }, {ui::ControlStyle::Primary}, true);
      break;
    case Page::Defeat:
      ui::header(root, "冒险结束", "你的角色已经倒下。");
      control(
          root, {480, 355, 320, 64}, "返回主菜单",
          [this] { navigate(Page::Menu); }, {ui::ControlStyle::Primary}, true);
      break;
  }
  if (keyboardMode_ && defaultAction_) {
    const auto found =
        std::find(controls_.begin(), controls_.end(), defaultAction_);
    focused_ = static_cast<int>(found - controls_.begin());
    defaultAction_->setKeyboardFocus(true);
  }
}
void MainMenuScene::map(Node* root) {
  ui::text(root, "灰影回廊", 62, 54, 45, Color3B(246, 225, 190));
  ui::text(root, "第 1 章 · 路线图", 64, 102, 18, ui::Muted);
  ui::ornament(root, 62, 1219, 134);
  ui::panel(root, {872, 34, 348, 68}, ui::Panel, ui::Bronze, 9);
  ui::artwork(root, art::heroAvatar(run_->hero()), {882, 40, 56, 56});
  ui::text(root, run_->heroName(), 953, 54, 20, ui::Gold);
  ui::artwork(root, art::Health, {953, 69, 21, 21});
  ui::text(root,
           std::to_string(run_->hp()) + "/" + std::to_string(run_->maxHp()),
           980, 79, 18);
  ui::text(root, "奖励牌 " + std::to_string(run_->rewards().size()), 1085, 79,
           18, ui::Jade);

  ui::artwork(root, art::Energy, {1085, 42, 22, 24});
  ui::text(root,
           "能量 " + std::to_string(ContentCatalog::maxEnergy(run_->wins())),
           1112, 54, 17, ui::Gold);
  const auto equipped =
      ContentCatalog::equippedRelics(run_->hero(), run_->wins());
  for (std::size_t i = 0; i < equipped.size(); ++i) {
    const float left = 300.0f + static_cast<float>(i) * 178.0f;
    const auto relic =
        ContentCatalog::relicInfo(equipped[i], run_->difficulty());
    ui::artwork(root, art::relicIcon(equipped[i]), {left, 47, 44, 44});
    ui::boxedLabel(root, relic.name, {left + 49, 53, 119, 32}, 19, ui::Gold);
  }

  const auto route = [this, root](float x1, float y1, float x2, float y2,
                                  Encounter branch) {
    const bool available = run_->canStart(branch);
    const bool cleared = run_->hasCleared(branch);
    const auto color = cleared     ? Color4F(ui::Jade)
                       : available ? ui::Bronze
                                   : ui::Edge;
    ui::line(root, x1, y1, x2, y2, Color4F(0.025f, 0.035f, 0.044f, 0.9f), 4);
    ui::line(root, x1, y1, x2, y2, color, 1.8f);
  };
  route(284, 371, 511, 258, Encounter::Elite);
  route(284, 371, 511, 484, Encounter::Infection);
  route(761, 258, 982, 371, Encounter::Elite);
  route(761, 484, 982, 371, Encounter::Infection);

  const auto node = [this, root](ui::Box box, Encounter fight) {
    const bool available = run_->canStart(fight);
    const bool cleared = run_->hasCleared(fight);
    const auto rim = cleared     ? Color4F(ui::Jade)
                     : available ? ui::Bronze
                                 : ui::Edge;
    ui::plate(root, box, available ? ui::Active : ui::Panel, rim, 12);
    auto icon = ui::artwork(root, art::routeIcon(fight),
                            {box.x + 14, box.y + 23, 49, 49});
    if (icon && !available && !cleared) icon->setOpacity(140);
    ui::text(root, ContentCatalog::encounterName(fight), box.x + 73, box.y + 35,
             21, available ? ui::Gold : ui::Ink);
    ui::text(root,
             cleared     ? "已完成"
             : available ? "可进入"
                         : "未解锁",
             box.x + 73, box.y + 68, 16,
             available || cleared ? ui::Jade : ui::Muted);
    if (available) {
      control(
          root, box, "", [this, fight] { startBattle(fight); },
          {ui::ControlStyle::Tile, ui::Jade}, !defaultAction_);
    }
  };
  node({62, 324, 242, 94}, Encounter::Normal);
  node({509, 211, 252, 94}, Encounter::Elite);
  node({509, 437, 252, 94}, Encounter::Infection);
  node({970, 324, 247, 94}, Encounter::Boss);

  const char* instruction = "挑战灰影回廊的最终守卫。";
  if (run_->canStart(Encounter::Normal))
    instruction = "点击「普通战」开始第 1 场战斗。";
  if (run_->canStart(Encounter::Elite))
    instruction = "精英会轮流攻防，毒雾里的敌人会让你陷入易伤。";
  if (run_->canResupply()) {
    ui::panel(root, {342, 551, 596, 130}, ui::Panel, ui::Bronze, 12);
    ui::text(root, "首领前补给 · 可选一项", 640, 577, 22, ui::Gold, true);
    const bool hasRest = run_->campHeal() > 0;
    const bool canRest = hasRest && run_->hp() < run_->maxHp();
    const std::string rest =
        canRest   ? "休整 · 恢复 " + std::to_string(run_->campHeal()) + " 生命"
        : hasRest ? "生命已满"
                  : "营地只提供补给牌";
    control(root, {363, 605, 267, 52}, rest,
            [this] {
              if (run_->restAtCamp()) navigate(Page::Map);
            },
            {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false, canRest,
             19});
    const auto card = cardInfo(run_->branchSupply());
    control(
        root, {648, 605, 267, 52}, std::string("取走补给 · ") + card.name,
        [this] {
          if (run_->takeCampCard()) navigate(Page::Map);
        },
        {ui::ControlStyle::Primary, ui::Gold, nullptr, "", false, true, 19});
  } else {
    ui::panel(root, {344, 589, 592, 55}, ui::Panel, ui::Bronze, 10);
    ui::text(root, instruction, 640, 616, 20, ui::Gold, true);
  }
  control(root, {62, 624, 180, 54}, "返回主菜单",
          [this] { navigate(Page::Menu); }, {ui::ControlStyle::Secondary});
}

void MainMenuScene::lobby(Node* root) {
  ui::header(root, "双人局域网大厅", "本地界面演示");
  ui::panel(root, {65, 174, 520, 395});
  ui::panel(root, {610, 174, 605, 395});
  ui::text(root, "房间设置", 105, 223, 28);
  ui::text(root, "示例地址  192.168.1.105 : 7777", 105, 280, 20, ui::Muted);
  control(
      root, {105, 335, 440, 56},
      previewReady_ ? "已创建演示房间" : "创建演示房间",
      [this] {
        previewReady_ = true;
        navigate(Page::Lobby);
      },
      {ui::ControlStyle::Primary, ui::Gold, nullptr, "", false, !previewReady_},
      !previewReady_);
  ui::text(root, "房间成员与准备状态", 650, 223, 28);
  ui::panel(root, {650, 270, 525, 77}, previewReady_ ? ui::Active : ui::Raised);
  ui::panel(root, {650, 365, 525, 77}, previewReady_ ? ui::Active : ui::Raised);
  ui::text(root, "P1  铁甲守卫", 674, 308, 22);
  ui::text(root, "P2  绝命毒师（演示席位）", 674, 403, 22);
  ui::text(root, previewReady_ ? "已就绪" : "等待创建房间", 1030, 308, 18,
           ui::Jade);
  ui::text(root, previewReady_ ? "已就绪" : "等待创建房间", 1030, 403, 18,
           ui::Jade);
  control(root, {65, 618, 185, 56}, "离开大厅",
          [this] { navigate(Page::Menu); }, {ui::ControlStyle::Secondary});
  if (previewReady_) {
    control(
        root, {930, 618, 285, 56}, "开始合作战斗演示",
        [this] { startBattle(Encounter::Normal, true); },
        {ui::ControlStyle::Primary}, true);
  }
}

void MainMenuScene::reward(Node* root) {
  ui::header(root, "战斗胜利", "选一张牌加入牌组。跳过也能获得遗物和能量。");
  const int next_wins = run_->wins() + 1;
  const auto reward =
      ContentCatalog::equippedRelics(run_->hero(), next_wins).back();
  const auto relic = ContentCatalog::relicInfo(reward, run_->difficulty());
  ui::plate(root, {556, 22, 664, 98}, ui::Panel, ui::Bronze, 12);
  auto* icon = ui::artwork(root, art::relicIcon(reward), {571, 38, 65, 65});
  if (icon) {
    const float scale = icon->getScale();
    icon->runAction(Sequence::create(ScaleTo::create(0.22f, scale * 1.12f),
                                     ScaleTo::create(0.24f, scale), nullptr));
  }
  ui::boxedLabel(root, std::string("获得遗物 · ") + relic.name,
                 {652, 31, 275, 30}, 23, ui::Gold);
  ui::boxedLabel(root, relic.effect, {652, 64, 544, 46}, 17, ui::Ink, false,
                 true);
  ui::artwork(root, art::Energy, {968, 31, 27, 29});
  ui::boxedLabel(
      root,
      "能量上限  " + std::to_string(ContentCatalog::maxEnergy(run_->wins())) +
          " → " + std::to_string(ContentCatalog::maxEnergy(next_wins)),
      {1003, 31, 192, 30}, 20, ui::Jade);
  const auto choices = ContentCatalog::rewardCards(
      run_->hero(), run_->activeEncounter(), run_->difficulty());
  for (std::size_t i = 0; i < choices.size(); ++i) {
    const Card card = choices[i];
    const float x = 233.0f + i * 286.0f;
    ui::cardFace(root, {x, 151, 242, 391}, card, run_->hero());
    ui::text(root, "加入牌组", x + 121, 568, 17, ui::Jade, true);
    control(
        root, {x - 5, 146, 252, 438}, "",
        [this, card] {
          if (run_->claimReward(card)) navigate(Page::Map);
        },
        {ui::ControlStyle::Tile, ui::Gold}, i == 0);
  }
  ui::text(root, "这里展示的是基础数值。抽到手时，卡牌的品级会影响效果和费用。",
           640, 687, 16, ui::Muted, true);
  control(root, {482, 604, 316, 56}, "跳过选牌，返回地图",
          [this] {
            if (run_->skipReward()) navigate(Page::Map);
          },
          {ui::ControlStyle::Secondary});
}

void MainMenuScene::startBattle(Encounter encounter, bool preview) {
  if (navigationPending_) return;
  const auto run = preview ? std::make_shared<RunState>(Hero::Guard) : run_;
  if (!run || !run->startBattle(encounter)) return;
  navigationPending_ = true;
  Director::getInstance()->replaceScene(BattleScene::createScene(
      run, encounter, preview, preview ? run_ : nullptr));
}
}  // namespace deckbuilder
