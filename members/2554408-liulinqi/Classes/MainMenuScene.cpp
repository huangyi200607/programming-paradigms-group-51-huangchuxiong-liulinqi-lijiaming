#include "MainMenuScene.h"

#include <chrono>
#include <cstdlib>
#include <new>
#include <utility>

#include "2d/CCActionInstant.h"
#include "2d/CCActionInterval.h"
#include "AdventureArt.h"
#include "BattleScene.h"
#include "CardView.h"
#include "Expansion/Events/EventScene.h"
#include "Expansion/Upgrade/UpgradePanel.h"
#include "MenuControls.h"
#include "PersonalUi/ProgressPanels.h"
#include "base/CCDirector.h"
#include "base/CCEventDispatcher.h"
#include "base/CCEventListenerKeyboard.h"
#include "base/CCEventListenerMouse.h"
#include "base/ccUtils.h"
#include "Coop/CoopSession.h"
#include "Network/NetSession.h"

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
    using Key = EventKeyboard::KeyCode;

    if (page_ == Page::Lobby && lobbyJoinMode_ &&
        !coop::CoopSession::instance().inRoom()) {
      if (key >= Key::KEY_0 && key <= Key::KEY_9) {
        const int digit =
            static_cast<int>(key) - static_cast<int>(Key::KEY_0);
        if (lobbyIpInput_.size() < 15)
          lobbyIpInput_.push_back(static_cast<char>('0' + digit));
        refreshLobbyLabels();
        return;
      }
      if (key == Key::KEY_PERIOD) {
        if (lobbyIpInput_.size() < 15) lobbyIpInput_.push_back('.');
        refreshLobbyLabels();
        return;
      }
      if (key == Key::KEY_BACKSPACE) {
        if (!lobbyIpInput_.empty()) lobbyIpInput_.pop_back();
        refreshLobbyLabels();
        return;
      }
      if (key == Key::KEY_RETURN || key == Key::KEY_ENTER) {
        coop::CoopSession::instance().joinRoom(lobbyIpInput_, 7777);
        navigate(Page::Lobby);
        return;
      }
    }

    if (navigationPending_) return;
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

  schedule([this](float) { pollLobby(); }, 0.10f, "lobby-poll");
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
  if (page_ == Page::Save || page_ == Page::Upgrade) {
    navigate(Page::Map);
    return;
  }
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
  const auto seed = static_cast<std::uint64_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
  run_ = std::make_shared<RunState>(hero_, difficulty_, seed);
  personal::begin(run_);
  navigate(Page::Map);
}

void MainMenuScene::progressPage(Node* root) {
  const personal::PanelButton button =
      [this, root](ui::Box box, const std::string& title,
                   std::function<void()> action, bool enabled) {
        control(root, box, title, std::move(action),
                {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false,
                 enabled, 20});
      };
  if (page_ == Page::History) {
    personal::drawHistoryPanel(root, personal::readHistory(), historyFilter_,
        historyPage_, button,
        [this](std::size_t page) {
          historyPage_ = page;
          navigate(Page::History);
        },
        [this](statistics::HistoryFilter filter) {
          historyFilter_ = filter;
          historyPage_ = 0;
          navigate(Page::History);
        },
        [this] { navigate(Page::Menu); });
    return;
  }
  const bool loading = page_ == Page::Load;
  personal::drawSavePanel(root, loading, hasRun(), personal::readSave(),
      progressNotice_, button,
      [this, loading] {
        if (!loading) {
          progressNotice_ = personal::fileStatusText(personal::save(run_));
          navigate(Page::Save);
          return;
        }
        auto loaded = personal::readSave();
        if (!loaded.run || !loaded.session) {
          progressNotice_ = personal::fileStatusText(loaded.status);
          navigate(Page::Load);
          return;
        }
        run_ = std::move(loaded.run);
        personal::resume(run_, std::move(*loaded.session));
        hero_ = run_->hero();
        difficulty_ = run_->difficulty();
        navigate(Page::Map);
      },
      [this, loading] { navigate(loading ? Page::Menu : Page::Map); });
}

void MainMenuScene::upgradePage(Node* root) {
  expansion::drawUpgradePanel(
      root, *run_, upgradeSelection_,
      [this, root](ui::Box box, const std::string& title,
                   std::function<void()> action, const ui::ControlLook& look) {
        control(root, box, title, std::move(action), look);
      },
      [this](std::size_t index) {
        upgradeSelection_ = index;
        navigate(Page::Upgrade);
      },
      [this] {
        if (!upgradeSelection_.has_value()) return;
        const auto idx = *upgradeSelection_;
        auto& session = coop::CoopSession::instance();
        if (session.inRoom()) {
          if (session.hasLocalCampChoice()) return;
          session.submitCampChoice("UPGRADE", static_cast<int>(idx));
          navigate(Page::Map);
          return;
        }
        const bool ok = submitAdventureAction(
            "UPGRADE_AT_CAMP",
            {{"INDEX", std::to_string(idx)}},
            [this, idx] { return run_->upgradeAtCamp(idx); });
        if (ok) navigate(Page::Map);
      },
      [this] { navigate(Page::Map); });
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
  lobbyIpLabel_ = nullptr;
  lobbyStatusLabel_ = nullptr;
  lobbyP1Label_ = nullptr;
  lobbyP2Label_ = nullptr;
  lobbyP1ReadyLabel_ = nullptr;
  lobbyP2ReadyLabel_ = nullptr;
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
    case Page::Upgrade:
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
    case Page::Save:
    case Page::Load:
    case Page::History:
      progressPage(root);
      break;
    case Page::Upgrade:
      upgradePage(root);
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
          [this] { 
            if (coop::CoopSession::instance().inRoom())
              coop::CoopSession::instance().leaveRoom();
            navigate(Page::Menu);
           },
            {ui::ControlStyle::Primary}, true);
      break;
    case Page::Defeat:
      ui::header(root, "冒险结束", "你的角色已经倒下。");
      control(
          root, {480, 355, 320, 64}, "返回主菜单",
          [this] {
            if (coop::CoopSession::instance().inRoom())
              coop::CoopSession::instance().leaveRoom();
            navigate(Page::Menu);
          },
          {ui::ControlStyle::Primary}, true);
      break;
  }
  if ((page_ == Page::Victory || page_ == Page::Defeat) &&
      personal::historyPending(run_)) {
    control(root, {480, 552, 320, 46}, "历史写入失败 · 重试",
            [this] {
              personal::retryHistory(run_);
              navigate(page_);
            }, {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false, true, 18});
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
  auto& session = coop::CoopSession::instance();
    if (session.inRoom()) {
      if (session.hasRemoteProposal()) {
        const auto enc = session.remoteProposalEncounter();
        ui::panel(root, {340, 470, 600, 150}, ui::Panel, ui::Bronze, 12);
        ui::text(root,
                 "队友提议进入 " +
                     std::string(ContentCatalog::encounterName(enc)),
                 640, 510, 24, ui::Gold, true);
        control(root, {380, 560, 250, 46}, "同意",
                [this] {
                  auto& s = coop::CoopSession::instance();
                  const auto e = s.remoteProposalEncounter();
                  s.acceptRemoteProposal();
                  if (s.role() == coop::CoopSession::Role::Host)
                    startCoopBattleInternal(e);
                },
                {ui::ControlStyle::Primary, ui::Jade}, true);
        control(root, {650, 560, 250, 46}, "拒绝",
                [this] {
                  coop::CoopSession::instance().rejectRemoteProposal();
                  navigate(Page::Map);
                },
                {ui::ControlStyle::Secondary, ui::Gold});
      } else if (session.hasLocalProposal()) {
        const auto enc = session.localProposalEncounter();
        ui::panel(root, {340, 480, 600, 120}, ui::Panel, ui::Bronze, 12);
        ui::text(root,
                 "等待队友同意进入 " +
                     std::string(ContentCatalog::encounterName(enc)),
                 640, 540, 22, ui::Gold, true);
      }
    }
  ui::text(root, "第 1 章 · 路线图", 64, 102, 18, ui::Muted);
  ui::ornament(root, 62, 1219, 134);
    if (coop::CoopSession::instance().inRoom()) {
    auto& s = coop::CoopSession::instance();
    std::string msg;
    if (s.hasLocalCampChoice()) {
      msg += "你已选择：" + s.localCampChoice();
      if (s.hasRemoteCampChoice()) msg += " · 队友已选择";
      else msg += " · 等待队友";
    } else if (s.hasRemoteCampChoice()) {
      msg += "队友已选择，请选择你的补给";
    }
    if (!msg.empty()) {
      ui::text(root, msg, 640, 544, 18, ui::Gold, true);
    }
  }
  ui::panel(root, {872, 34, 348, 68}, ui::Panel, ui::Bronze, 9);
  ui::artwork(root, art::heroAvatar(run_->hero()), {882, 40, 56, 56});
  ui::text(root, run_->heroName(), 953, 54, 20, ui::Gold);
  ui::artwork(root, art::Health, {953, 69, 21, 21});
  ui::text(root,
           std::to_string(run_->hp()) + "/" + std::to_string(run_->maxHp()),
           980, 79, 18);
  ui::text(root, "牌组 " + std::to_string(run_->battleDeck().size()) + " 张",
           1085, 79, 18, ui::Jade);

  ui::artwork(root, art::Energy, {1085, 42, 22, 24});
  ui::text(root,
           "能量 " + std::to_string(ContentCatalog::maxEnergy(run_->wins())),
           1112, 54, 17, ui::Gold);
  const auto equipped = run_->equippedRelics();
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

  const bool isGuest =
      coop::CoopSession::instance().inRoom() &&
      coop::CoopSession::instance().role() == coop::CoopSession::Role::Guest;
  const bool inCoop = coop::CoopSession::instance().inRoom();

  for (std::size_t index = 0; index < 2; ++index) {
    const auto* state = run_->eventSlot(index);
    const bool visit = run_->canVisitEvent(index);
    const bool resolved = state && state->receipt.has_value();
    const char* detail =
        resolved ? "已结算 · 查看结果"
        : visit  ? (index == 0 ? "可探索 · 可跳过" : "营地前探索 · 可跳过")
        : run_->wins() < static_cast<int>(index + 1)
            ? "战后解锁"
            : "本阶段已结束";
    const char* title =
        state && (visit || resolved)
            ? expansion::events::findEvent(*state->event)->name
            : (index == 0 ? "？ 回廊奇遇" : "？ 首领前奇遇");
    const float x = index == 0 ? 62.0f : 970.0f;
    control(root, {x, 462, 242, 70}, title,
            [this, index] {
              if (auto* scene =
                      expansion::events::EventScene::createScene(run_, index)) {
                navigationPending_ = true;
                Director::getInstance()->replaceScene(scene);
              }
            },
            {ui::ControlStyle::Secondary, resolved ? ui::Jade : ui::Gold,
             nullptr, detail, false, visit && !inCoop && !isGuest, 20});
  }

  std::string instruction = "挑战灰影回廊的最终守卫。";
  if (run_->canStart(Encounter::Normal))
    instruction = "点击「普通战」开始第 1 场战斗。";
  if (run_->canStart(Encounter::Elite))
    instruction = "精英会轮流攻防，毒雾里的敌人会让你陷入易伤。";
  if (const auto slot = run_->upgradedDeckIndex())
    instruction =
        "已强化 " +
        expansion::displayName({run_->battleDeck()[*slot], true}) +
        " · 可以挑战首领";

  if (run_->canResupply()) {
    const bool canUpgrade = run_->canUpgradeAtCamp();
    ui::panel(root, canUpgrade ? ui::Box{299, 551, 682, 130}
                               : ui::Box{342, 551, 596, 130},
              ui::Panel, ui::Bronze, 12);
    ui::text(root, "首领前补给 · 可选一项", 640, 577, 22, ui::Gold, true);
    const bool hasRest = run_->campHeal() > 0;
    const bool canRest = hasRest && run_->hp() < run_->maxHp();
    const std::string rest =
        canRest   ? "休整 · 恢复 " + std::to_string(run_->campHeal()) + " 生命"
        : hasRest ? "生命已满"
                  : "营地只提供补给牌";
    control(root,
            canUpgrade ? ui::Box{319, 605, 202, 52}
                       : ui::Box{363, 605, 267, 52},
            rest,
            [this, canRest] {
              auto& session = coop::CoopSession::instance();
              if (session.inRoom()) {
                if (!canRest) return;
                if (session.hasLocalCampChoice()) return;
                session.submitCampChoice("REST");
                navigate(Page::Map);
                return;
              }
              const bool ok = submitAdventureAction(
                  "REST_AT_CAMP", {},
                  [this] { return run_->restAtCamp(); });
              if (ok) navigate(Page::Map);
            },
            {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false, canRest,
             19});
    const auto card = cardInfo(run_->branchSupply());
    control(root,
            canUpgrade ? ui::Box{537, 605, 206, 52}
                       : ui::Box{648, 605, 267, 52},
            std::string("取走补给 · ") + card.name,
            [this] {
              auto& session = coop::CoopSession::instance();
              if (session.inRoom()) {
                if (session.hasLocalCampChoice()) return;
                session.submitCampChoice("CARD");
                navigate(Page::Map);
                return;
              }
              const bool ok = submitAdventureAction(
                  "TAKE_CAMP_CARD", {},
                  [this] { return run_->takeCampCard(); });
              if (ok) navigate(Page::Map);
            },
            {ui::ControlStyle::Primary, ui::Gold, nullptr, "", false, true, 19});
    if (canUpgrade) {
      control(root, {759, 605, 202, 52}, "强化卡牌",
              [this] {
                upgradeSelection_.reset();
                navigate(Page::Upgrade);
              },
              {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false, true,
               19});
    }
  } else {
    ui::panel(root, {344, 589, 592, 55}, ui::Panel, ui::Bronze, 10);
    ui::text(root, instruction, 640, 616, 20, ui::Gold, true);
  }

  control(root, {62, 624, 180, 54}, "返回主菜单",
          [this] { navigate(Page::Menu); }, {ui::ControlStyle::Secondary});
  control(root, {1019, 624, 180, 54},
          isGuest ? "存档由房主控制" : "保存进度",
          [this, isGuest] {
            if (isGuest) return;
            progressNotice_.clear();
            navigate(Page::Save);
          },
          {ui::ControlStyle::Secondary, ui::Gold, nullptr, "", false,
           !isGuest, 20});
}

void MainMenuScene::lobby(Node* root) {
  auto& session = coop::CoopSession::instance();
  const auto ips = net::NetSession::instance().localIPv4Addresses();
  const bool hosting = session.role() == coop::CoopSession::Role::Host;
  const bool connected = session.inRoom();

  ui::header(root, "双人局域网大厅",
             connected ? "已连接 · 准备同步" : "创建或加入房间");

  ui::panel(root, {65, 174, 520, 395});
  ui::panel(root, {610, 174, 605, 395});

  ui::text(root, "房间设置", 105, 223, 28);
  std::string localIpText = "本机局域网 IP: ";
  if (ips.empty())
    localIpText += "未检测到（可用 127.0.0.1 本机测试）";
  else {
    for (std::size_t i = 0; i < ips.size(); ++i) {
      if (i) localIpText += " / ";
      localIpText += ips[i];
    }
    localIpText += " : 7777";
  }
  ui::text(root, localIpText, 105, 270, 18, ui::Gold);

  if (session.state() == coop::CoopSession::State::Idle ||
      session.state() == coop::CoopSession::State::Error) {
    control(root, {105, 312, 440, 52}, "创建房间（监听 7777）",
            [this] {
              lobbyJoinMode_ = false;
              coop::CoopSession::instance().createRoom(7777);
              navigate(Page::Lobby);
            },
            {ui::ControlStyle::Primary, ui::Gold, nullptr, "", false, true, 20},
            true);

    control(root, {105, 374, 210, 50},
            lobbyJoinMode_ ? "输入 IP 模式" : "输入对方 IP",
            [this] {
              lobbyJoinMode_ = true;
              navigate(Page::Lobby);
            },
            {ui::ControlStyle::Secondary, ui::Gold, nullptr, "",
             lobbyJoinMode_, true, 18});

    lobbyIpLabel_ = ui::text(
        root, "目标 IP: " + lobbyIpInput_ + " : 7777", 105, 445, 20,
        ui::Ink);
    ui::text(root, "键盘输入数字和点号，Backspace 删除，Enter 连接",
             105, 475, 15, ui::Muted);

    control(root, {330, 374, 215, 50}, "加入房间",
            [this] {
              coop::CoopSession::instance().joinRoom(lobbyIpInput_, 7777);
              navigate(Page::Lobby);
            },
            {ui::ControlStyle::Primary, ui::Jade, nullptr, "", false, true, 18});
  } else {
    lobbyIpLabel_ = ui::text(
        root, "目标 IP: " + lobbyIpInput_ + " : 7777", 105, 322, 20,
        ui::Ink);
    ui::text(root,
             hosting ? "你是房主（P1），等待访客加入"
                     : "你是访客（P2），正在连接/等待房主",
             105, 365, 19, ui::Gold);
    ui::text(root, "如无法连接，请允许程序通过 Windows 防火墙",
             105, 400, 16, ui::Muted);
  }
  ui::text(root, "难度", 105, 524, 18, ui::Muted);
  {
    constexpr std::array<Difficulty, 4> levels{
        Difficulty::Novice, Difficulty::Standard, Difficulty::Nightmare,
        Difficulty::Hell};
    for (std::size_t i = 0; i < levels.size(); ++i) {
      const auto level = levels[i];
      const bool selected = session.difficulty() == level;
      const bool canPick = hosting;
      control(
          root, {105.0f + 100.0f * static_cast<float>(i), 544, 92, 34},
          ContentCatalog::difficulty(level).name,
          [level] {
            coop::CoopSession::instance().setDifficulty(level);
            auto* current = dynamic_cast<MainMenuScene*>(
                cocos2d::Director::getInstance()->getRunningScene());
            if (current) current->navigate(MainMenuScene::Page::Lobby);
          },
          {ui::ControlStyle::Secondary, selected ? ui::Jade : ui::Gold,
           nullptr, "", selected, canPick, 16},
          false);
    }
  }
  ui::text(root, "房间成员与准备状态", 650, 223, 28);

  const std::string localName =
      ContentCatalog::hero(session.localHero()).name;
  const std::string remoteName =
      ContentCatalog::hero(session.remoteHero()).name;

  ui::panel(root, {650, 270, 525, 77},
            connected ? ui::Active : ui::Raised);
  ui::panel(root, {650, 365, 525, 77},
            connected ? ui::Active : ui::Raised);

  const std::string p1Text =
      hosting ? ("P1  " + std::string(localName) + "（你）")
              : ("P1  " + std::string(remoteName));
  const std::string p2Text =
      hosting ? ("P2  " + std::string(remoteName))
              : ("P2  " + std::string(localName) + "（你）");
  const bool p1Ready =
      hosting ? session.localReady() : session.remoteReady();
  const bool p2Ready =
      hosting ? session.remoteReady() : session.localReady();

  lobbyP1Label_ = ui::text(root, p1Text, 674, 308, 22);
  lobbyP2Label_ = ui::text(root, p2Text, 674, 403, 22);
  lobbyP1ReadyLabel_ =
      ui::text(root, connected ? (p1Ready ? "已准备" : "未准备")
                               : "等待连接",
               1030, 308, 18, p1Ready ? ui::Jade : ui::Muted);
  lobbyP2ReadyLabel_ =
      ui::text(root, connected ? (p2Ready ? "已准备" : "未准备")
                               : "等待连接",
               1030, 403, 18, p2Ready ? ui::Jade : ui::Muted);

  lobbyStatusLabel_ =
      ui::text(root, session.statusText(), 650, 475, 19, ui::Gold);
  ui::text(root, "准备后由房主开始合作战斗；双方共享敌人并轮流行动。",
           650, 515, 16, ui::Muted);

  control(root, {65, 618, 185, 56}, "离开大厅",
          [this] {
            coop::CoopSession::instance().leaveRoom();
            navigate(Page::Menu);
          },
          {ui::ControlStyle::Secondary});

  if (connected) {
    control(root, {650, 618, 230, 56},
            session.localReady() ? "取消准备" : "准备",
            [this] {
              coop::CoopSession::instance().toggleReady();
              navigate(Page::Lobby);
            },
            {ui::ControlStyle::Primary,
             session.localReady() ? ui::Gold : ui::Jade, nullptr, "", false,
             true, 20},
            !session.localReady());
  }
  if (session.canStartBattle()) {
    control(root, {910, 618, 305, 56}, "开始合作战斗",
            [this] {
              coop::CoopSession::instance().requestStartBattle();
            },
            {ui::ControlStyle::Primary, ui::Jade}, true);
  }

  lobbyUiSignature_ = lobbySignature();
}

void MainMenuScene::pollLobby() {
  auto& session = coop::CoopSession::instance();
  session.poll();

  net::NetMessage advMsg;
  while (session.popAdventureMessage(advMsg)) {
    if (advMsg.type == "RUN_SYNC") {
      handleRunSync(advMsg);
    } else if (advMsg.type == "RUN_ACTION") {
      handleRunAction(advMsg);
    } else if (advMsg.type == "COOP_BATTLE_START") {
      handleCoopBattleStart(advMsg);
    }
  }

  Encounter pendingEnc = Encounter::Normal;
  if (session.consumePendingStart(pendingEnc)) {
    startCoopBattleInternal(pendingEnc);
    return;
  }

  processCampChoices();

  // 双方都选完奖励，Host 广播进入地图
  if (session.inRoom() &&
      session.role() == coop::CoopSession::Role::Host &&
      session.hasLocalRewardChoice() && session.hasRemoteRewardChoice()) {
    session.clearRewardChoices();
    broadcastRunSync("Map");
    navigate(Page::Map);
    return;
  }

  if (session.consumeStartRequest()) {
    startCoopAdventure();
    return;
  }

  if (page_ == Page::Lobby) {
    const auto sig = lobbySignature();
    if (sig != lobbyUiSignature_) {
      lobbyUiSignature_ = sig;
      render();
    } else {
      refreshLobbyLabels();
    }
  } else if (page_ == Page::Map) {
    refreshMapUi();
  }
}

void MainMenuScene::refreshLobbyLabels() {
  if (page_ != Page::Lobby) return;
  auto& session = coop::CoopSession::instance();
  const bool connected = session.inRoom();
  const bool hosting = session.role() == coop::CoopSession::Role::Host;

  if (lobbyIpLabel_)
    lobbyIpLabel_->setString("目标 IP: " + lobbyIpInput_ + " : 7777");
  if (lobbyStatusLabel_)
    lobbyStatusLabel_->setString(session.statusText());

  if (lobbyP1Label_) {
    lobbyP1Label_->setString(
        hosting ? ("P1  " + std::string(ContentCatalog::hero(session.localHero()).name) + "（你）")
                : ("P1  " + std::string(ContentCatalog::hero(session.remoteHero()).name)));
  }
  if (lobbyP2Label_) {
    lobbyP2Label_->setString(
        hosting ? ("P2  " + std::string(ContentCatalog::hero(session.remoteHero()).name))
                : ("P2  " + std::string(ContentCatalog::hero(session.localHero()).name) + "（你）"));
  }

  const bool p1Ready =
      hosting ? session.localReady() : session.remoteReady();
  const bool p2Ready =
      hosting ? session.remoteReady() : session.localReady();
  if (lobbyP1ReadyLabel_) {
    lobbyP1ReadyLabel_->setString(connected ? (p1Ready ? "已准备" : "未准备")
                                            : "等待连接");
    lobbyP1ReadyLabel_->setTextColor(
        Color4B(p1Ready ? ui::Jade : ui::Muted));
  }
  if (lobbyP2ReadyLabel_) {
    lobbyP2ReadyLabel_->setString(connected ? (p2Ready ? "已准备" : "未准备")
                                            : "等待连接");
    lobbyP2ReadyLabel_->setTextColor(
        Color4B(p2Ready ? ui::Jade : ui::Muted));
  }
}

std::string MainMenuScene::lobbySignature() const {
  const auto& s = coop::CoopSession::instance();
  return std::to_string(static_cast<int>(s.role())) + ":" +
         std::to_string(static_cast<int>(s.state())) + ":" +
         (s.inRoom() ? "1" : "0") + ":" +
         (s.localReady() ? "1" : "0") + ":" +
         (s.remoteReady() ? "1" : "0") + ":" +
         (s.canStartBattle() ? "1" : "0") + ":" +
         (lobbyJoinMode_ ? "1" : "0") + ":" +
         std::to_string(static_cast<int>(s.localHero())) + ":" +
         std::to_string(static_cast<int>(s.remoteHero())) + ":" +
         std::to_string(static_cast<int>(s.difficulty())) + ":" + 
         s.statusText();
}

void MainMenuScene::startCoopBattleInternal(Encounter encounter) {
  if (navigationPending_) return;
  auto& session = coop::CoopSession::instance();
  if (session.role() != coop::CoopSession::Role::Host) return;
  if (!run_ || !run_->startBattle(encounter)) return;
  navigationPending_ = true;
  const auto seed = static_cast<std::uint64_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
  broadcastRunSync("Map");
  net::NetMessage startMsg;
  startMsg.type = "COOP_BATTLE_START";
  startMsg.fields["ENCOUNTER"] =
      std::to_string(static_cast<int>(encounter));
  startMsg.fields["SEED"] = std::to_string(seed);
  net::NetSession::instance().send(startMsg);
  auto* scene = BattleScene::createCoopScene(true, run_, encounter, seed);
  if (scene)
    cocos2d::Director::getInstance()->replaceScene(scene);
  else
    navigationPending_ = false;
}

void MainMenuScene::broadcastRunSync(const std::string& pageName) {
  if (!run_) return;
  auto& session = coop::CoopSession::instance();
  if (!session.inRoom() ||
      session.role() != coop::CoopSession::Role::Host)
    return;
  net::NetMessage msg;
  msg.type = "RUN_SYNC";
  msg.fields = run_->exportState();
  msg.fields["PAGE"] = pageName;
  net::NetSession::instance().send(msg);
}

void MainMenuScene::handleRunSync(const net::NetMessage& msg) {
  auto& session = coop::CoopSession::instance();
  if (session.role() != coop::CoopSession::Role::Guest) return;

  const bool newRun = msg.getInt("NEW_RUN", 0) != 0;
  if (newRun || !run_) {
    run_ = std::make_shared<RunState>(session.localHero(),
                                      session.difficulty());
  }
  run_->importState(msg.fields, /*sharedOnly=*/true);

  const auto pageName = msg.get("PAGE");
  if (pageName == "Reward") {
    session.clearRewardChoices();   // 进入奖励页前确保状态干净
    MainMenuScene::showResult(run_);
  } else if (pageName == "Map") {
    session.clearRewardChoices();   
    MainMenuScene::showMap(run_);
  } else if (pageName == "Defeat") {
    MainMenuScene::showResult(run_);
  } else if (pageName == "Home") {
    MainMenuScene::showHome(run_);
  } else if (pageName == "Upgrade") {
    navigate(Page::Upgrade);
  } else if (pageName == "Load") {
    navigate(Page::Load);
  } else if (pageName == "History") {
    navigate(Page::History);
  } else if (pageName == "Lobby") {
    navigate(Page::Lobby);
  }
}

void MainMenuScene::handleCoopBattleStart(const net::NetMessage& msg) {
  if (navigationPending_) return;
  const auto encounter = static_cast<Encounter>(msg.getInt("ENCOUNTER", 0));
  const auto seed = msg.getU64("SEED", 0);

  if (run_ && run_->phase() != RunState::Phase::Battle) {
    run_->startBattle(encounter);
  }

  navigationPending_ = true;
  auto* scene =
      BattleScene::createCoopScene(false, run_, encounter, seed);
  if (scene)
    cocos2d::Director::getInstance()->replaceScene(scene);
  else
    navigationPending_ = false;
}

void MainMenuScene::handleRunAction(const net::NetMessage& msg) {
  if (!run_) return;
  const auto action = msg.get("ACTION");
  bool changed = false;

  if (action == "START_BATTLE") {
    const auto encounter =
        static_cast<Encounter>(msg.getInt("ENCOUNTER", 0));
    if (run_->startBattle(encounter)) {
      navigationPending_ = true;
      const auto seed = static_cast<std::uint64_t>(
          std::chrono::steady_clock::now().time_since_epoch().count());

      broadcastRunSync("Map");
      net::NetMessage startMsg;
      startMsg.type = "COOP_BATTLE_START";
      startMsg.fields["ENCOUNTER"] =
          std::to_string(static_cast<int>(encounter));
      startMsg.fields["SEED"] = std::to_string(seed);
      net::NetSession::instance().send(startMsg);

      auto* scene = BattleScene::createCoopScene(true, run_, encounter, seed);
      if (scene)
        cocos2d::Director::getInstance()->replaceScene(scene);
      else
        navigationPending_ = false;
    }
    return;
  } else if (action == "CLAIM_REWARD") {
    const auto card = static_cast<Card>(msg.getInt("CARD", 0));
    changed = run_->claimReward(card);
  } else if (action == "SKIP_REWARD") {
    changed = run_->skipReward();
  } else if (action == "REST_AT_CAMP") {
    changed = run_->restAtCamp();
  } else if (action == "TAKE_CAMP_CARD") {
    changed = run_->takeCampCard();
  } else if (action == "UPGRADE_AT_CAMP") {
    const auto index = static_cast<std::size_t>(msg.getInt("INDEX", 0));
    changed = run_->upgradeAtCamp(index);
  }

  if (changed) {
    broadcastRunSync("Map");
    navigate(Page::Map);
  }
}

bool MainMenuScene::submitAdventureAction(
    const std::string& action,
    const std::map<std::string, std::string>& args,
    std::function<bool()> hostAction) {
  auto& session = coop::CoopSession::instance();
  if (session.inRoom() &&
      session.role() == coop::CoopSession::Role::Guest) {
    net::NetMessage msg;
    msg.type = "RUN_ACTION";
    msg.fields = args;
    msg.fields["ACTION"] = action;
    net::NetSession::instance().send(msg);
    return false;
  }
  const bool ok = hostAction();
  if (ok) broadcastRunSync("Map");
  return ok;
}

void MainMenuScene::startCoopAdventure() {
  if (navigationPending_) return;
  auto& session = coop::CoopSession::instance();
  if (session.role() != coop::CoopSession::Role::Host) return;
  run_ = std::make_shared<RunState>(session.localHero(), session.difficulty());
  page_ = Page::Map;

  net::NetMessage msg;
  msg.type = "RUN_SYNC";
  msg.fields = run_->exportState();
  msg.fields["PAGE"] = "Map";
  msg.fields["NEW_RUN"] = "1";
  net::NetSession::instance().send(msg);

  navigate(Page::Map);
}

void MainMenuScene::processCampChoices() {
  auto& session = coop::CoopSession::instance();
  if (!session.inRoom()) return;
  if (!session.hasLocalCampChoice() || !session.hasRemoteCampChoice())
    return;
  if (!run_) return;

  const auto choice = session.localCampChoice();
  const auto idx = session.localCampChoiceIndex();
  if (choice == "REST") {
    run_->restAtCamp();
  } else if (choice == "CARD") {
    run_->takeCampCard();
  } else if (choice == "UPGRADE" && idx >= 0) {
    run_->upgradeAtCamp(static_cast<std::size_t>(idx));
  }

  session.clearCampChoices();
  if (session.role() == coop::CoopSession::Role::Host)
    broadcastRunSync("Map");
  navigate(Page::Map);
}

void MainMenuScene::refreshMapUi() {
  auto& session = coop::CoopSession::instance();
  const std::string sig =
      std::string(session.hasLocalProposal() ? "L" : "-") +
      (session.hasRemoteProposal() ? "R" : "-") +
      (session.hasLocalCampChoice() ? "c" : "-") +
      (session.hasRemoteCampChoice() ? "C" : "-");
  if (sig == mapUiSignature_) return;
  mapUiSignature_ = sig;
  render();
}

void MainMenuScene::reward(Node* root) {
  auto& session = coop::CoopSession::instance();

  // 本地已选牌，显示等待界面
  if (session.inRoom() && session.hasLocalRewardChoice()) {
    ui::header(root, "战斗胜利", "已选牌，等待对方...");
    ui::text(root,
             session.role() == coop::CoopSession::Role::Host
                 ? "你已选牌，等待队友"
                 : "你已选牌，等待房主同步",
             640, 360, 30, ui::Gold, true);
    return;
  }

  const int next_wins = run_->wins() + 1;
  const auto reward =
      ContentCatalog::equippedRelics(run_->hero(), next_wins).back();
  const auto equipped = run_->equippedRelics();
  const bool alreadyOwned =
      std::find(equipped.begin(), equipped.end(), reward) != equipped.end();
  ui::header(root, "战斗胜利",
             alreadyOwned ? "选一张牌加入牌组。跳过也会提升能量上限。"
                          : "选一张牌加入牌组。跳过也能获得遗物和能量。");
  const auto relic = ContentCatalog::relicInfo(reward, run_->difficulty());
  ui::plate(root, {556, 22, 664, 98}, ui::Panel, ui::Bronze, 12);
  auto* icon = ui::artwork(root, art::relicIcon(reward), {571, 38, 65, 65});
  if (icon) {
    const float scale = icon->getScale();
    icon->runAction(Sequence::create(ScaleTo::create(0.22f, scale * 1.12f),
                                     ScaleTo::create(0.24f, scale), nullptr));
  }
  ui::boxedLabel(root,
                 std::string(alreadyOwned ? "已拥有遗物 · " : "获得遗物 · ") +
                     relic.name,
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
          auto& s = coop::CoopSession::instance();
          if (!s.inRoom()) {
            if (run_->claimReward(card)) navigate(Page::Map);
            return;
          }
          if (!run_->claimReward(card)) return;
          s.markLocalRewardChoice();
          navigate(Page::Reward);
        },
        {ui::ControlStyle::Tile, ui::Gold}, i == 0);
  }
  ui::text(root, "这里展示的是基础数值。抽到手时，卡牌的品级会影响效果和费用。",
           640, 687, 16, ui::Muted, true);
  control(root, {482, 604, 316, 56}, "跳过选牌，返回地图",
          [this] {
            auto& s = coop::CoopSession::instance();
            if (!s.inRoom()) {
              if (run_->skipReward()) navigate(Page::Map);
              return;
            }
            if (!run_->skipReward()) return;
            s.markLocalRewardChoice();
            navigate(Page::Reward);
          },
          {ui::ControlStyle::Secondary});
}

void MainMenuScene::startBattle(Encounter encounter, bool preview) {
  if (navigationPending_) return;

  auto& session = coop::CoopSession::instance();
  if (!preview && session.inRoom()) {
    session.proposeBattle(encounter);
    navigate(Page::Map);
    return;
  }

  const auto run = preview ? std::make_shared<RunState>(Hero::Guard) : run_;
  if (!run || !run->startBattle(encounter)) return;
  navigationPending_ = true;
  Director::getInstance()->replaceScene(BattleScene::createScene(
      run, encounter, preview, preview ? run_ : nullptr));
}
}  // namespace deckbuilder
