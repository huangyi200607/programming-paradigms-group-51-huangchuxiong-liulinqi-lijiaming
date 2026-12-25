#include "BattleScene.h"
#include "PersonalUi/PersonalProgress.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <thread>
#include <utility>

#include "2d/CCActionEase.h"
#include "2d/CCActionInstant.h"
#include "2d/CCActionInterval.h"
#include "AdventureArt.h"
#include "CardView.h"
#include "MainMenuScene.h"
#include "base/CCDirector.h"
#include "base/CCEventDispatcher.h"
#include "base/CCEventListenerKeyboard.h"
#include "base/CCEventListenerMouse.h"
#include "base/ccUtils.h"
#include "Coop/CoopSession.h"
#include "Network/NetSession.h"
#include <sstream>


namespace deckbuilder {
using cocos2d::Color3B;
using cocos2d::Color4B;
using cocos2d::DelayTime;
using cocos2d::Director;
using cocos2d::EaseOut;
using cocos2d::Event;
using cocos2d::EventKeyboard;
using cocos2d::EventListenerKeyboard;
using cocos2d::EventListenerMouse;
using cocos2d::EventMouse;
using cocos2d::FadeOut;
using cocos2d::Hide;
using cocos2d::MoveBy;
using cocos2d::MoveTo;
using cocos2d::Node;
using cocos2d::RotateTo;
using cocos2d::ScaleTo;
using cocos2d::Scene;
using cocos2d::Sequence;
using cocos2d::Spawn;
using cocos2d::Vec2;

float BattleScene::enemyCenter(std::size_t i, std::size_t count) {
  return count == 1 ? 938.0f : 794.0f + static_cast<float>(i) * 270.0f;
}

namespace {
using Expression = ActorSprite::Expression;
constexpr float kHitStopSeconds = 0.05f;

ActorSprite::ExpressionPaths expressionPaths(Hero hero) {
  ActorSprite::ExpressionPaths paths;
  for (std::size_t i = 0; i < paths.size(); ++i) {
    paths[i] = art::heroExpression(hero, static_cast<Expression>(i));
  }
  return paths;
}

ActorSprite::ExpressionPaths expressionPaths(const char* enemy) {
  ActorSprite::ExpressionPaths paths;
  for (std::size_t i = 0; i < paths.size(); ++i) {
    paths[i] = art::enemyExpression(enemy, static_cast<Expression>(i));
  }
  return paths;
}

bool lowHealth(int hp, int max_hp) {
  return hp > 0 && max_hp > 0 &&
         static_cast<float>(hp) / static_cast<float>(max_hp) < 0.30f;
}

Gesture cardGesture(Card card) {
  switch (card) {
    case Card::Slash:
      return Gesture::Strike;
    case Card::ArmorBreak:
      return Gesture::Heavy;
    case Card::TwinSlash:
      return Gesture::Combo;
    case Card::ShieldBash:
      return Gesture::ShieldRush;
    case Card::FumeWard:
    case Card::DistillRemedy:
    case Card::RaiseShield:
    case Card::WarCry:
    case Card::EmergencyHeal:
      return Gesture::Guard;
    default:
      return Gesture::Cast;
  }
}

bool hasReach(Gesture gesture) {
  return gesture == Gesture::Strike || gesture == Gesture::Heavy ||
         gesture == Gesture::Combo || gesture == Gesture::ShieldRush ||
         gesture == Gesture::Pounce || gesture == Gesture::Hammer;
}

Vec2 point(float x, float y) { return {x, ui::Height - y}; }

void writeFrameStats(std::ofstream& stream, int encounter, const char* phase,
                     std::vector<double>& times) {
  if (times.empty()) return;
  std::sort(times.begin(), times.end());
  const double total = std::accumulate(times.begin(), times.end(), 0.0);
  const auto percentile = [&](double p) {
    return times[static_cast<std::size_t>((times.size() - 1) * p)];
  };
  const auto overBudget =
      times.end() - std::upper_bound(times.begin(), times.end(), 1000.0 / 60.0);
  stream << std::fixed << std::setprecision(2) << encounter << ',' << phase
         << ',' << times.size() << ',' << 1000.0 * times.size() / total << ','
         << percentile(0.50) << ',' << percentile(0.95) << ','
         << percentile(0.99) << ',' << times.back() << ',' << overBudget
         << '\n';
}
}  // namespace

BattleScene* BattleScene::createScene(
    std::shared_ptr<RunState> run, Encounter encounter, bool preview,
    std::shared_ptr<RunState> previewReturnRun) {
  auto scene = BattleScene::create();
  scene->run_ = std::move(run);
  scene->encounter_ = encounter;
  scene->preview_ = preview;
  if (!preview) scene->statistics_.emplace(encounter);
  scene->previewReturnRun_ = std::move(previewReturnRun);
  scene->prepareBattle();
  scene->scheduleUpdate();
  return scene;
}

#if defined(DECKBUILDER_COMBAT_REPLAY)
namespace {
std::string environment(const char* name) {
  const char* value = std::getenv(name);
  return value ? value : "";
}

std::optional<Card> scriptedCard(char code) {
  switch (code) {
    case 's':
      return Card::Slash;
    case 'b':
      return Card::RaiseShield;
    case 'l':
      return Card::ArmorBreak;
    case 'h':
      return Card::ShieldBash;
    case 'p':
      return Card::WarCry;
    case 'd':
      return Card::VenomBlade;
    case 'w':
      return Card::SmokeScreen;
    case 'm':
      return Card::ToxicMist;
    case 'c':
      return Card::Catalyst;
    case 'x':
      return Card::Burst;
    case 't':
      return Card::TwinSlash;
    case 'f':
      return Card::PainFlare;
    case 'u':
      return Card::BloodSiphon;
    case 'j':
      return Card::EmergencyHeal;
    default:
      return std::nullopt;
  }
}

}  // namespace

BattleScene* BattleScene::createReplayFromEnvironment() {
  const auto* option = std::getenv("DECKBUILDER_COMBAT_REPLAY");
  if (!option || !*option || !std::getenv("DECKBUILDER_FRAME_LOG"))
    return nullptr;
  const std::string mode(option);
  if (mode != "guard" && mode != "alchemist" && mode != "elite" &&
      mode != "boss" && mode != "infection" && mode != "team")
    return nullptr;
  const auto hero = mode == "alchemist" ? Hero::Alchemist : Hero::Guard;
  const auto encounter = mode == "elite"       ? Encounter::Elite
                         : mode == "boss"      ? Encounter::Boss
                         : mode == "infection" ? Encounter::Infection
                                               : Encounter::Normal;
  const auto level = environment("DECKBUILDER_SOLO_LEVEL");
  const auto difficulty = level == "novice"      ? Difficulty::Novice
                          : level == "nightmare" ? Difficulty::Nightmare
                          : level == "hell"      ? Difficulty::Hell
                                                 : Difficulty::Standard;
  auto run = std::make_shared<RunState>(hero, difficulty);
  const auto plan = environment("DECKBUILDER_SOLO_PLAN");
  if (!plan.empty() && encounter == Encounter::Normal && mode != "team") {
    const auto divider = plan.find('|');
    const auto next =
        divider == std::string::npos ? divider : plan.find('|', divider + 1);
    const auto rewards = environment("DECKBUILDER_SOLO_REWARDS");
    if (divider == std::string::npos || next == std::string::npos ||
        rewards.size() != 2)
      return nullptr;
    const auto first = scriptedCard(rewards[0]);
    const auto second = scriptedCard(rewards[1]);
    if (!first || !second || !run->startBattle(encounter)) return nullptr;
    auto script = std::make_shared<ScriptedReplay>();
    script->actions = {plan.substr(0, divider),
                       plan.substr(divider + 1, next - divider - 1),
                       plan.substr(next + 1)};
    script->rewards = {*first, *second};
    script->route = environment("DECKBUILDER_SOLO_ROUTE") == "infection"
                        ? Encounter::Infection
                        : Encounter::Elite;
    script->rest = environment("DECKBUILDER_SOLO_CAMP") != "card";
    script->captures = environment("DECKBUILDER_SOLO_CAPTURES");
    auto* scene = createScene(run, encounter, false);
    scene->script_ = std::move(script);
    scene->startReplay();
    return scene;
  }
  if (encounter != Encounter::Normal) {
    if (!run->startBattle(Encounter::Normal) ||
        !run->resolveBattle(Encounter::Normal, true) ||
        !run->claimReward(Card::ArmorBreak))
      return nullptr;
  }
  if (encounter == Encounter::Boss) {
    if (!run->startBattle(Encounter::Elite) ||
        !run->resolveBattle(Encounter::Elite, true) ||
        !run->claimReward(Card::ShieldBash) || !run->takeCampCard())
      return nullptr;
  }
  if (!run->startBattle(encounter)) return nullptr;
  auto* scene = createScene(run, encounter, mode == "team");
  scene->startReplay();
  return scene;
}

void BattleScene::startReplay() {
  replay_ = true;
  if (const auto* path = std::getenv("DECKBUILDER_CAPTURE_RULES")) {
    scheduleOnce(
        [this, output = std::string(path)](float) {
          showRules();
          cocos2d::utils::captureScreen(
              [](bool, const std::string&) { Director::getInstance()->end(); },
              output);
        },
        1.0f, "capture-rules");
    return;
  }
  schedule([this](float) { replayStep(); }, 0.14f, CC_REPEAT_FOREVER, 1.2f,
           "combat-replay");
}

void BattleScene::replayStep() {
  if (!hud_ || locked_ || finished_) return;
  if (script_) {
    playScriptedMove();
    return;
  }
  if (proof_index_ < proof_moves_.size()) {
    const auto move = proof_moves_[proof_index_++];
    if (move.index < 0)
      endTurn();
    else {
      selectCard(static_cast<unsigned>(move.index));
      playCard(move.target);
    }
    return;
  }
  if (combat_.difficulty == Difficulty::Hell) return;
  for (std::size_t i = 0; i < combat_.hand.size(); ++i) {
    if (!combat_.canPay(i)) continue;
    for (int target = -1; target < static_cast<int>(combat_.unitCount);
         ++target) {
      if (!combat_.playable(i, target)) continue;
      selectCard(static_cast<unsigned>(i));
      playCard(target);
      return;
    }
  }
  endTurn();
}

void BattleScene::recordReplay(const char* result) const {
  std::ofstream log(frameLog_ + ".outcomes.csv", std::ios::app);
  log.seekp(0, std::ios::end);
  if (log.tellp() == 0) log << "stage,encounter,round,hp,result\n";
  log << (script_ ? script_->stage + 1 : 1) << ','
      << static_cast<int>(encounter_) << ',' << combat_.round << ','
      << combat_.hp << ',' << result << '\n';
}

void BattleScene::playScriptedMove() {
  auto& cursor = script_->offset;
  const auto& actions = script_->actions[script_->stage];
  const auto invalid = [this] {
    recordReplay("invalid plan");
    Director::getInstance()->end();
  };
  if (cursor >= actions.size()) {
    invalid();
    return;
  }
  const char code = actions[cursor++];
  if (code == 'e') {
    endTurn();
    return;
  }
  const auto card = scriptedCard(code);
  if (!card) {
    invalid();
    return;
  }
  const auto hand = std::find_if(
      combat_.hand.begin(), combat_.hand.end(),
      [card](const solo::HandCard& item) { return item.card == *card; });
  const auto info = cardInfo(*card);
  int target = -1;
  if (info.targetsEnemy && cursor < actions.size())
    target = actions[cursor++] - '0';
  const auto index = static_cast<std::size_t>(hand - combat_.hand.begin());
  if (!combat_.playable(index, target)) {
    invalid();
    return;
  }
  selectCard(static_cast<unsigned>(index));
  playCard(target);
}

void BattleScene::finishScriptedReplay(bool won) {
  recordReplay(won ? "won" : "lost");
  auto* director = Director::getInstance();
  if (!won || encounter_ == Encounter::Boss) {
    director->end();
    return;
  }
  const auto next =
      encounter_ == Encounter::Normal ? script_->route : Encounter::Boss;
  if (!run_->claimReward(script_->rewards[script_->stage]) ||
      (next == Encounter::Boss &&
       !(script_->rest ? (run_->hp() == run_->maxHp() || run_->restAtCamp())
                       : run_->takeCampCard())) ||
      !run_->startBattle(next)) {
    recordReplay("invalid transition");
    director->end();
    return;
  }
  ++script_->stage;
  script_->offset = 0;
  auto* scene = createScene(run_, next, false);
  scene->script_ = script_;
  scene->startReplay();
  director->replaceScene(scene);
}

void BattleScene::captureReplayExpression(Expression expression, float dt) {
  if (capture_expression_ != expression) {
    capture_expression_ = expression;
    capture_elapsed_ = 0.0f;
  }
  capture_elapsed_ += dt;
  if (!script_ || script_->captures.empty() || script_->capturing) return;
  if (capture_elapsed_ < (expression == Expression::Defeat ? 0.22f : 0.13f))
    return;
  constexpr std::array<const char*, ActorSprite::kExpressionCount> names{
      "idle", "attack", "hurt", "guard", "low_hp", "victory", "defeat"};
  const auto index = static_cast<std::size_t>(expression);
  if (script_->captured[index]) return;
  script_->capturing = true;
  const auto path = script_->captures + "-" + names[index] + ".png";
  cocos2d::utils::captureScreen(
      [script = script_, index](bool saved, const std::string&) {
        script->captured[index] = saved;
        script->capturing = false;
      },
      path);
}
#endif

void BattleScene::prepareBattle() {
  if (const auto* path = std::getenv("DECKBUILDER_FRAME_LOG")) frameLog_ = path;
  if (coopMode_) {
    setupCoopCombat();
    return;
  }
  const solo::Input input{run_->hero(),
                          run_->difficulty(),
                          encounter_,
                          run_->hp(),
                          run_->maxHp(),
                          run_->wins(),
                          run_->openingHandSize(),
                          run_->battleDeck(),
                          preview_,
                          run_->upgradedDeckIndex(),
                          run_->eventRelics()};
  auto seed = static_cast<std::uint64_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
#if defined(DECKBUILDER_COMBAT_REPLAY)
  if (const auto* fixed = std::getenv("DECKBUILDER_SOLO_SEED"))
    seed = std::strtoull(fixed, nullptr, 10);
#endif
  if (input.difficulty != Difficulty::Hell || preview_) {
    combat_ = solo::Combat(input, seed);
    openArena();
    return;
  }
  loading_ = ui::board(
      this, encounter_ == Encounter::Boss ? art::BossBattle : art::Battle, 145);
  ui::panel(loading_, {376, 285, 528, 130}, ui::Panel, ui::Bronze, 12);
  ui::text(loading_, "地狱 · 校验战斗", 640, 329, 30, ui::Gold, true);
  ui::text(loading_, "守望者正在核对这场战斗的牌序。", 640, 374, 19, ui::Ink,
           true);
  preparation_ = std::make_shared<Preparation>();
  const auto preparation = preparation_;
  std::thread([input, seed, preparation] {
    try {
      preparation->result = solo::verifyHell(input, seed);
    } catch (const std::exception&) {
      preparation->result.reset();
    }
    preparation->ready.store(true, std::memory_order_release);
  }).detach();
}

void BattleScene::finishPreparation() {
  auto preparation = std::move(preparation_);
  loading_->removeFromParent();
  loading_ = nullptr;
  if (!preparation->result) {
    loading_ = ui::board(this, art::Battle, 165);
    ui::panel(loading_, {350, 257, 580, 208}, ui::Panel, ui::Bronze, 12);
    ui::text(loading_, "未能验证当前牌组的胜路", 640, 310, 29, ui::Gold, true);
    ui::text(loading_, "这场战斗尚未开始，可以返回路线后重试。", 640, 353, 18,
             ui::Ink, true);
    ui::button(
        loading_, {520, 386, 240, 49}, "返回路线",
        [this] {
          if (run_->retreat(encounter_)) MainMenuScene::showMap(run_);
        },
        true, 20);
#if defined(DECKBUILDER_COMBAT_REPLAY)
    if (replay_) {
      combat_.hp = run_->hp();
      recordReplay("unverified");
      Director::getInstance()->end();
    }
#endif
    return;
  }
  combat_ = std::move(preparation->result->start);
#if defined(DECKBUILDER_COMBAT_REPLAY)
  proof_moves_ = std::move(preparation->result->moves);
#endif
  openArena();
}

void BattleScene::openArena() {
  setup();
  buildArena();
  if (!preview_ && !combat_.hand.empty()) {
    hand_opening_ = 0.0f;
    locked_ = true;
  }
  render();
  showTurnBanner("第 1 回合 · 玩家行动");
  if (combat_.shield > 0) flashRelic(Relic::StrengthBadge);
  if (std::any_of(combat_.hand.begin(), combat_.hand.end(),
                  [](const solo::HandCard& item) {
                    return item.fortune == solo::Fortune::Legendary;
                  })) {
    showTurnBanner("绝世牌现身");
  }
}

void BattleScene::setup() {
  switch (encounter_) {
    case Encounter::Normal:
      enemies_ = {{"哥布林哨兵", art::Goblin}};
      break;
    case Encounter::Elite:
      enemies_ = {{"铁面精英", art::Skeleton}, {"影纹术士", art::Goblin}};
      break;
    case Encounter::Infection:
      enemies_ = {{"孢雾行者", art::Goblin}};
      break;
    case Encounter::Boss:
      enemies_ = {{"诅咒守卫", art::Boss}};
      break;
  }

  const Hero hero = displayHero();
  const bool guard = hero == Hero::Guard;
  if (coopMode_) {
    const int wins = std::clamp(combat_.maxEnergy - 3, 0, 2);
    relics_ = ContentCatalog::equippedRelics(hero, wins);
  } else {
    relics_ = run_->equippedRelics();
  }
  addLog("中毒绕过敌盾 · 易伤 +50%");
  addLog("虚弱 · 攻击 −25%");
  addLog(guard ? "换回合最多保留 12 盾" : "换回合时护盾清零");
  if (combat_.shield > 0)
    addLog("守护徽章 · +" + std::to_string(combat_.shield) + " 盾");
  if (preview_) {
    const Hero teammate = guard ? Hero::Alchemist : Hero::Guard;
    const int max_hp = teammate == Hero::Guard ? 80 : 70;
    teammate_ = TeammateStatus{teammate, max_hp, max_hp, 0, 3, 3};
  }
  if (coopMode_) {
    refreshCoopTeammate();
  }
}

void BattleScene::refreshCoopTeammate() {
  if (!coopMode_ || !coop_) return;
  const int other = 1 - localPlayer_;
  const auto& p = coop_->player(other);

  TeammateStatus status;
  status.hero = p.hero;
  status.hp = p.hp;
  status.max_hp = p.maxHp;
  status.shield = p.shield;
  status.energy = static_cast<int>(p.energy);
  status.max_energy = p.maxEnergy;
  setTeammateStatus(status);
}

Hero BattleScene::displayHero() const {
  if (coopMode_ && coop_) return combat_.hero;
  return run_ ? run_->hero() : Hero::Guard;
}

void BattleScene::buildArena() {
  const bool boss = encounter_ == Encounter::Boss;
  board_ = ui::board(this, boss ? art::BossBattle : art::Battle, 14);
  ui::shade(board_, {0, 370, ui::Width, 350}, Color4B(4, 7, 11, 0),
            Color4B(4, 7, 11, 242), -2);
  auto stage = Node::create();
  board_->addChild(stage);
  markers_ = Node::create();
  stage->addChild(markers_);
  const Hero hero = displayHero();
  heroActor_ = ActorSprite::createActor(
      art::heroFull(hero), {HeroX - 124, ArenaFloor - 313, 248, 313},
      false, expressionPaths(hero), art::heroFace(hero));
  if (heroActor_) stage->addChild(heroActor_, 1);
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    const float x = enemyCenter(i, enemies_.size());
    const float size = boss ? 330.0f : 247.0f;
    auto& enemy = enemies_[i];
    enemy.actor = ActorSprite::createActor(
        enemy.artwork, {x - size * 0.5f, ArenaFloor - size, size, size}, true,
        expressionPaths(enemy.artwork), art::enemyFace(enemy.artwork));
    if (enemy.actor) {
      stage->addChild(enemy.actor, 1);
    }
  }
  motion_.init(board_, this, boss);
  updateActorStatus();
  auto mouse = EventListenerMouse::create();
  mouse->onMouseMove = CC_CALLBACK_1(BattleScene::cursorMoved, this);
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);
  auto keyboard = EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](EventKeyboard::KeyCode key, Event*) {
    if (key == EventKeyboard::KeyCode::KEY_F3) {
      auto director = Director::getInstance();
      director->setDisplayStats(!director->isDisplayStats());
    }
    if (key == EventKeyboard::KeyCode::KEY_ESCAPE) {
      if (relic_description_)
        closeRelicDescription();
      else if (locked_)
        return;
      else if (rules_)
        showRules();
      else if (deckOpen_)
        showDeck();
      else if (selected_ >= 0)
        selectCard(static_cast<unsigned>(selected_));
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);
}

EnemyIntent BattleScene::enemyIntent(std::size_t index,
                                     bool forecast_poison) const {
  if (coopMode_ && coop_) {
    const int target = coop_->chooseEnemyTarget(index);
    return coop_->intent(index, target, forecast_poison);
  }
  return combat_.intent(index, forecast_poison);
}

Vec2 BattleScene::impactPoint(int target) const {
  if (target < 0) return point(HeroX, 260);
  return point(enemyCenter(static_cast<std::size_t>(target), enemies_.size()),
               encounter_ == Encounter::Boss ? 240.0f : 285.0f);
}

void BattleScene::refresh() {
  scheduleOnce([this](float) { render(); }, 0, "redraw");
}

void BattleScene::update(float dt) {
  if (preparation_) {
    if (preparation_->ready.load(std::memory_order_acquire))
      finishPreparation();
    return;
  }
  if (coopMode_) {
    pollCoopNetwork();
    refreshCoopTeammate();
  }

  if (!hud_) return;
  const auto now = std::chrono::steady_clock::now();
  if (!frameLog_.empty() &&
      lastFrame_ != std::chrono::steady_clock::time_point{}) {
    const double interval =
        std::chrono::duration<double, std::milli>(now - lastFrame_).count();
    auto& samples = locked_ ? actionFrames_ : idleFrames_;
    if (frameWarmupMs_ < 1600.0)
      frameWarmupMs_ += interval;
    else if (samples.size() < 54000)
      samples.push_back(interval);
  }
  lastFrame_ = now;
  const float elapsed = std::min(dt, 0.075f);
#if defined(DECKBUILDER_COMBAT_REPLAY)
  if (replay_ && (replayTime_ += elapsed) >= (script_ ? 100.0f : 35.0f)) {
    if (script_) recordReplay("timed out");
    Director::getInstance()->end();
    return;
  }
#endif
  const float paused = std::min(hit_stop_, elapsed);
  hit_stop_ -= paused;
  const float combat_dt = elapsed - paused;
  if (heroActor_) heroActor_->tick(combat_dt);
  updatePortrait();
  for (auto& enemy : enemies_) {
    if (enemy.actor) enemy.actor->tick(combat_dt);
  }
#if defined(DECKBUILDER_COMBAT_REPLAY)
  if (script_ && heroActor_)
    captureReplayExpression(heroActor_->expression(), elapsed);
#endif
  motion_.tick(elapsed, combat_dt);
  tickHealth(playerHud_, elapsed);
  for (auto& hud : enemyHud_) tickHealth(hud, elapsed);
  tickHealth(teammate_hud_, elapsed);
  updateHand(elapsed);

  if (!cues_.empty() && (cues_.front().delay -= combat_dt) <= 0.0f) {
    auto action = std::move(cues_.front().action);
    cues_.pop_front();
    action();
  }
}

void BattleScene::onExit() {
  if (!frameLog_.empty()) {
    std::ofstream stream(frameLog_, std::ios::app);
    stream.seekp(0, std::ios::end);
    if (stream.tellp() == 0)
      stream << "encounter,phase,samples,average_fps,p50_ms,p95_ms,p99_ms,"
                "worst_ms,frames_over_60_budget\n";
    writeFrameStats(stream, static_cast<int>(encounter_), "idle", idleFrames_);
    writeFrameStats(stream, static_cast<int>(encounter_), "action",
                    actionFrames_);
  }
  Scene::onExit();
}

void BattleScene::cursorMoved(EventMouse* event) {
  if (locked_ || deckOpen_ || rules_ || finished_) return;
  const Vec2 cursor(event->getCursorX(), event->getCursorY());
  const int previous_hover = hovered_;
  hovered_ = -1;
  int top_order = -1;
  for (std::size_t i = 0; i < card_slots_.size(); ++i) {
    const auto* node = card_slots_[i]->node;
    const auto local = node->convertToNodeSpace(cursor);
    const int order = node->getLocalZOrder();
    const float bottom =
        static_cast<int>(i) == previous_hover ? -120.0f : -104.0f;
    if (std::abs(local.x) <= 74.0f && local.y >= bottom && local.y <= 104.0f &&
        order >= top_order) {
      hovered_ = static_cast<int>(i);
      top_order = order;
    }
  }
  if (selected_ < 0 || selected_ >= static_cast<int>(cardBoxes_.size())) return;
  const auto* node = card_slots_[static_cast<std::size_t>(selected_)]->node;
  const auto origin = node->convertToWorldSpace(Vec2(0, 101.0f));
  const auto theme = ui::cardTheme(
      cardInfo(combat_.hand[static_cast<std::size_t>(selected_)].card).kind);
  motion_.aim(origin, cursor, theme.accent);
}

void BattleScene::selectCard(unsigned index) {
  if (locked_ || finished_ || deckOpen_ || rules_ ||
      index >= combat_.hand.size())
    return;
  selected_ =
      selected_ == static_cast<int>(index) ? -1 : static_cast<int>(index);
  message_.clear();
  motion_.clearAim();
  if (selected_ >= 0 && !canPlayerPay(static_cast<std::size_t>(selected_)))
    message_ = solo::cardCost(combat_.hand[index]) > combat_.energy
                   ? "当前能量不足"
                   : "这张牌本回合已达到使用上限";
  refresh();
}

void BattleScene::flyCard(solo::HandCard card, const HandFace& from,
                          float duration) {
  if (flying_card_) flying_card_->removeFromParent();
  auto* played = Node::create();
  flying_card_ = played;
  board_->addChild(played, 5);
  played->setCascadeOpacityEnabled(true);
  ui::cardFace(played, {-70, ui::Height - 101, 140, 202}, card.card,
               displayHero(), true, true, card.fortune,
               preview_ ? combat_.shield : -1, !preview_, card.upgraded);
  played->setPosition(from.node->getPosition());
  played->setScale(from.node->getScale());
  played->setRotation(from.node->getRotation());
  played->runAction(Sequence::create(
      Spawn::create(
          EaseOut::create(MoveTo::create(duration, point(640, 221)), 2.1f),
          ScaleTo::create(duration, 1.06f), RotateTo::create(duration, 0),
          nullptr),
      DelayTime::create(0.12f),
      Spawn::create(MoveBy::create(0.20f, Vec2(28, 86)), FadeOut::create(0.20f),
                    ScaleTo::create(0.20f, 0.82f), nullptr),
      Hide::create(), nullptr));
}

void BattleScene::playCard(int target) {
  if (locked_ || finished_ || deckOpen_ || rules_ || selected_ < 0) return;
  const auto slot = static_cast<std::size_t>(selected_);
  if (slot >= combat_.hand.size()) return;
  const bool playable = coopMode_
                            ? (coop_ && coop_->playable(localPlayer_, slot, target))
                            : combat_.playable(slot, target);
  if (!combat_.playable(slot, target)) {
    message_ = !combat_.canPay(slot) ? "能量不足或已达到治疗次数上限"
               : cardInfo(combat_.hand[slot].card).targetsEnemy
                   ? "选择一名存活敌人"
                   : "选择己方角色";
    refresh();
    return;
  }
  if (coopMode_ && !coopHost_) {
    if (!canCoopActLocally()) return;
    net::NetMessage msg;
    msg.type = "PLAY_CARD";
    msg.fields["PLAYER"] = "1";
    msg.fields["HAND"] = std::to_string(slot);
    msg.fields["TARGET"] = std::to_string(target);
    net::NetSession::instance().send(msg);
    locked_ = true;
    coopPending_ = true;
    selected_ = -1;
    hovered_ = -1;
    message_.clear();
    motion_.clearAim();              
    refresh();
    return;
  }
  const auto item = combat_.hand[slot];
  const Card card = item.card;
  const Gesture gesture = cardGesture(card);
  const float delay = ActorSprite::contactTime(gesture);
  locked_ = true;
  selected_ = -1;
  hovered_ = -1;
  message_.clear();
  motion_.clearAim();
  if (slot < card_slots_.size()) {
    flyCard(item, *card_slots_[slot], delay);
    card_slots_[slot]->node->setVisible(false);
  }
  turnButton_->setVisible(false);
  turnBusy_->setVisible(true);
  if (heroActor_) {
    heroActor_->setExpression(gesture == Gesture::Guard ||
                                      card == Card::SmokeScreen
                                  ? Expression::Guard
                                  : Expression::Attack);
    const float reach =
        hasReach(gesture)
            ? std::max(0.0f, impactPoint(target).x - HeroX - 115.0f)
            : 0.0f;
    heroActor_->animate(gesture, 1.0f, reach);
  }
  if (target >= 0 && gesture == Gesture::Cast) {
    const Vec2 at = impactPoint(target);
    if (card == Card::Catalyst || card == Card::Burst) {
      motion_.fire(card == Card::Burst ? Impact::Burst : Impact::Catalyst, at,
                   at, delay);
    } else {
      constexpr float release = 0.10f;
      motion_.fire(Impact::Bottle, impactPoint(-1) + Vec2(42, 36), at,
                   delay - release, release);
    }
  }
  queue(delay, [this, slot, target] { resolveCard(slot, target); });
}

void BattleScene::resolveCard(std::size_t index, int target) {
  const auto item = combat_.hand[index];
  const Card card = item.card;
  const auto& info = cardInfo(card);
  std::optional<solo::PlayResult> event;
  if (coopMode_) {
    if (coopHost_) {
      event = coop_->play(localPlayer_, index, target);
      if (event) {
        combat_ = coop_->makeViewForPlayer(localPlayer_);
        broadcastCoopState();
      }
    }
  } else {
    event = combat_.play(index, target);
  }
  if (!event) {
    locked_ = false;
    refresh();
    return;
  }
  const auto result = *event;
  if (statistics_) statistics_->cardPlayed(result);
  target = result.target;
  const auto at = impactPoint(target);
  if (result.gainedShield > 0) {
    const auto self = impactPoint(-1);
    motion_.fire(Impact::Ward, self, self);
    motion_.number("护盾 +" + std::to_string(result.gainedShield),
                   self + Vec2(0, 27), Color3B(149, 214, 255));
  }
  if (result.healed > 0)
    motion_.number("生命 +" + std::to_string(result.healed),
                   impactPoint(-1) + Vec2(0, 47), Color3B(167, 244, 161));
  if (result.core) {
    flashRelic(Relic::PoisonCore);
    addLog("淬毒吊坠 · 护盾 +2");
  }
  if (ContentCatalog::isUltimate(card)) {
    showTurnBanner(std::string(info.name) + " · 本战生效");
    motion_.fire(card == Card::Biohazard ? Impact::Burst : Impact::Ward, at,
                 at);
  }
  if (target >= 0) {
    const auto& unit = combat_.units[static_cast<std::size_t>(target)];
    const int first = result.hits[0];
    const int follow = result.hits[1];
    if (first > 0 || follow > 0 || result.poisonDamage > 0) {
      receiveHit(target, !unit.hp && follow == 0);
    } else if (result.blocked > 0) {
      if (auto* actor = enemies_[static_cast<std::size_t>(target)].actor) {
        actor->setExpression(Expression::Guard);
        actor->animate(Gesture::Guard, -1.0f);
      }
    }
    if (result.poison > 0) {
      motion_.number("中毒 +" + std::to_string(result.poison), at + Vec2(0, 48),
                     Color3B(171, 243, 105));
    }
    if (result.poisonDamage > 0) {
      motion_.number("毒伤 -" + std::to_string(result.poisonDamage),
                     at + Vec2(0, 35), Color3B(171, 243, 105));
      motion_.fire(Impact::Burst, at, at);
    }
    if (info.weak > 0) addLog("烟幕 · 敌攻降低 25%");
    if (info.vulnerable > 0) addLog("破甲 · 易伤 2 回合");
    if (card == Card::Slash || card == Card::ArmorBreak ||
        card == Card::ShieldBash || card == Card::TwinSlash) {
      const auto effect = card == Card::ShieldBash   ? Impact::ShieldRush
                          : card == Card::ArmorBreak ? Impact::Heavy
                                                     : Impact::Blade;
      motion_.fire(effect, impactPoint(-1), at);
      const float grade_impact = item.fortune == solo::Fortune::Upper    ? 2.5f
                                 : item.fortune == solo::Fortune::Middle ? 1.0f
                                                                         : 0.0f;
      heavyImpact((card == Card::Slash ? 4.0f : 8.0f) + grade_impact);
    } else if (card == Card::Burst || card == Card::Catalyst ||
               card == Card::PainFlare) {
      heavyImpact(card == Card::Burst ? 9.0f : 4.0f);
    }
    if (result.blocked > 0) motion_.fire(Impact::Ward, at, at);
    if (first > 0 || result.blocked > 0) {
      motion_.number(
          first > 0 ? "-" + std::to_string(first) : "格挡", at + Vec2(0, 28),
          first > 0 ? Color3B(255, 207, 140) : Color3B(148, 217, 255));
    }
    if (card == Card::TwinSlash && (unit.hp > 0 || follow > 0)) {
      queue(ActorSprite::kComboFollowup, [this, at, target, follow] {
        motion_.fire(Impact::Heavy, at + Vec2(100, 0), at);
        heavyImpact(6.0f);
        if (follow > 0) {
          motion_.number("-" + std::to_string(follow), at + Vec2(0, 40),
                         Color3B(255, 210, 151));
          receiveHit(target,
                     combat_.units[static_cast<std::size_t>(target)].hp == 0);
        }
      });
    }
  }
  updateActorStatus();
  addLog(std::string("出牌 · ") + info.name);
  refresh();
  if (battleFinished())
    queueVictory();
  else
    queue(0.38f, [this] {
      locked_ = false;
      refresh();
    });
}

void BattleScene::receiveHit(int target, bool fallen) {
  auto* actor = target < 0 ? heroActor_ : enemies_[target].actor;
  if (actor) {
    actor->setExpression(fallen ? Expression::Defeat : Expression::Hurt);
    actor->animate(fallen ? Gesture::Fall : Gesture::Hit,
                   target < 0 ? -1.0f : 1.0f);
  }
}

void BattleScene::heavyImpact(float strength) {
  hit_stop_ = kHitStopSeconds;
  motion_.shake(strength >= 12.0f ? 0.29f : 0.19f, strength);
}

void BattleScene::queueVictory() {
  if (heroActor_) heroActor_->setExpression(Expression::Victory);
  queue(0.68f, [this] { openResult(true); });
}

void BattleScene::updateActorStatus() {
  std::vector<Vec2> poisoned;
  if (heroActor_)
    heroActor_->setLowHealth(lowHealth(combat_.hp, combat_.maxHp));
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    const auto& unit = combat_.units[i];
    if (auto* actor = enemies_[i].actor)
      actor->setLowHealth(lowHealth(unit.hp, unit.maxHp));
    if (unit.hp > 0 && unit.poison > 0)
      poisoned.push_back(impactPoint(static_cast<int>(i)));
  }
  motion_.setPoisonedUnits(poisoned);
}

void BattleScene::endTurn() {
  if (locked_ || finished_ || deckOpen_ || rules_) return;

  if (coopMode_) {
    if (!canCoopActLocally()) return;
    if (!coopHost_) {
      net::NetMessage msg;
      msg.type = "END_TURN";
      msg.fields["PLAYER"] = "1";
      net::NetSession::instance().send(msg);
      locked_ = true;
      coopPending_ = true;
      selected_ = -1;
      hovered_ = -1;
      motion_.clearAim();
      refresh();
      return;
    }
    if (localPlayer_ == 0) {
      coopHostSwitchToP2();
      return;
    }
    coopHostEndP2Turn();
    return;
  }

  // ↓↓↓ 以下为单机流程，保持原样 ↓↓↓
  const auto event = combat_.startEnemyPhase();
  if (!event) return;
  locked_ = true;
  selected_ = -1;
  hovered_ = -1;
  message_.clear();
  motion_.clearAim();
  if (event->ringShield > 0) {
    flashRelic(Relic::GuardianRing);
    const auto player = impactPoint(-1);
    motion_.fire(Impact::Ward, player, player);
    const auto amount = std::to_string(event->ringShield);
    motion_.number("护盾 +" + amount, player + Vec2(0, 27),
                   Color3B(149, 214, 255));
    addLog("守护指环 · 护盾 +" + amount);
  }
  bool poison_tick = false;
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    const auto tick = combat_.tickEnemyPoison(i);
    if (statistics_) statistics_->poisonTick(tick);
    if (tick.damage <= 0) continue;
    poison_tick = true;
    const auto at = impactPoint(static_cast<int>(i));
    motion_.fire(Impact::Poison, at, at);
    motion_.number("毒伤 -" + std::to_string(tick.damage), at + Vec2(0, 24),
                   Color3B(167, 235, 103));
    receiveHit(static_cast<int>(i), combat_.units[i].hp == 0);
  }
  updateActorStatus();
  refresh();
  if (battleFinished()) {
    queueVictory();
    return;
  }
  queue(poison_tick ? 0.38f : 0.06f, [this] {
    showTurnBanner("敌方行动");
    enemyTurn(0);
  });
}

void BattleScene::enemyTurn(std::size_t index) {
  while (index < enemies_.size() && !combat_.units[index].hp) ++index;
  if (index == enemies_.size()) {
    startNextRound();
    return;
  }
  auto& enemy = enemies_[index];
  const EnemyIntent intent = enemyIntent(index);
  const bool defend = intent.type == IntentType::Defend;
  Gesture gesture = Gesture::Pounce;
  if (defend)
    gesture = Gesture::Guard;
  else if (intent.type == IntentType::Charge)
    gesture = Gesture::Charge;
  else if (intent.type == IntentType::Vulnerable ||
           intent.type == IntentType::Weaken)
    gesture = Gesture::Cast;
  else if (encounter_ == Encounter::Boss)
    gesture = Gesture::Hammer;
  if (enemy.actor) {
    enemy.actor->setExpression(defend ? Expression::Guard : Expression::Attack);
    const float reach =
        hasReach(gesture) ? enemyCenter(index, enemies_.size()) - HeroX - 115.0f
                          : 0.0f;
    enemy.actor->animate(gesture, -1.0f, reach);
  }
  queue(ActorSprite::contactTime(gesture),
        [this, index] { resolveEnemyIntent(index); });
}

void BattleScene::resolveEnemyIntent(std::size_t index) {
  const auto origin = impactPoint(static_cast<int>(index));
  const auto player = impactPoint(-1);
  const auto event = combat_.act(index);
  if (statistics_) statistics_->enemyAction(event);
  const auto intent = event.intent;
  const bool slam = intent.type == IntentType::Slam;
  const bool heavy = intent.type == IntentType::HeavyAttack || slam;
  if (intent.enraged && !slam)
    addLog("狂暴重击 · " + std::to_string(intent.amount));
  switch (intent.type) {
    case IntentType::Defend:
      motion_.fire(Impact::Ward, origin, origin);
      motion_.number("护盾 +" + std::to_string(intent.amount), origin,
                     Color3B(148, 217, 255));
      addLog("敌方架盾 · " + std::to_string(intent.amount));
      break;
    case IntentType::Charge:
      addLog("巨锤蓄力 · 下回合重砸");
      break;
    case IntentType::Vulnerable:
      motion_.fire(Impact::Enemy, origin, player);
      motion_.number("易伤 " + std::to_string(combat_.vulnerable), player,
                     Color3B(249, 153, 168));
      addLog("易伤 · 承受伤害提高 50%，护盾仍可抵挡");
      break;
    case IntentType::Weaken:
      motion_.fire(Impact::Enemy, origin, player);
      motion_.number("虚弱 " + std::to_string(combat_.weak), player,
                     Color3B(212, 161, 250));
      addLog("虚弱 · 物理攻击降 25%");
      break;
    case IntentType::Slam:
    case IntentType::HeavyAttack:
    case IntentType::Attack:
      showPlayerHit(event.hit, origin,
                    slam    ? Impact::Hammer
                    : heavy ? Impact::Heavy
                            : Impact::Enemy,
                    heavy);
      addLog(std::string(slam ? "巨锤重砸 · -" : "敌方攻击 · -") +
             std::to_string(event.hit.damage) + " 生命");
      break;
  }
  updateActorStatus();
  refresh();
  if (combat_.lost())
    queue(1.22f, [this] { openResult(false); });
  else
    queue(heavy ? 0.43f : 0.33f, [this, index] { enemyTurn(index + 1); });
}

void BattleScene::showPlayerHit(const solo::Hit& hit, const Vec2& origin,
                                Impact impact, bool heavy) {
  const auto player = impactPoint(-1);
  if (heavy) heavyImpact(impact == Impact::Hammer ? 14.0f : 7.0f);
  if (impact == Impact::Hammer) motion_.fire(impact, origin, player);
  if (hit.blocked > 0) motion_.fire(Impact::Ward, player, player);
  if (hit.damage > 0) {
    if (impact != Impact::Hammer) motion_.fire(impact, origin, player);
    motion_.playerDamaged();
    receiveHit(-1, combat_.lost());
  } else if (heroActor_) {
    heroActor_->setExpression(Expression::Guard);
    heroActor_->animate(Gesture::Guard, 1.0f);
  }
  motion_.number(hit.damage > 0 ? "-" + std::to_string(hit.damage) : "格挡",
                 player + Vec2(0, 30),
                 hit.damage > 0 ? ui::Rose : Color3B(148, 217, 255));
  updateActorStatus();
}

void BattleScene::startNextRound() {
  const bool legendary = combat_.nextRound();
  locked_ = false;
  showTurnBanner(legendary ? "绝世牌现身"
                           : "第 " + std::to_string(combat_.round) +
                                 " 回合 · 玩家行动");
  addLog(legendary ? "额外抽到一张绝世牌"
                   : "回合 " + std::to_string(combat_.round) + " · 能量恢复");
  if (combat_.shield > 0)
    addLog("坚壁 · 保留 " + std::to_string(combat_.shield) + " 盾");
  refresh();
}

void BattleScene::queue(float delay, std::function<void()> action) {
  cues_.push_back({delay, std::move(action)});
}

void BattleScene::addLog(const std::string& line) {
  log_.push_front(line);
  if (log_.size() > 6) log_.pop_back();
}

void BattleScene::showDeck() {
  if (locked_ || finished_) return;
  closeRelicDescription();
  deckOpen_ = !deckOpen_;
  selected_ = -1;
  message_.clear();
  motion_.clearAim();
  refresh();
}

bool BattleScene::battleFinished() const { return combat_.won(); }

BattleScene* BattleScene::createCoopScene(bool isHost,
                                          std::shared_ptr<RunState> run,
                                          Encounter encounter,
                                          std::uint64_t seed) {
  auto scene = BattleScene::create();
  scene->run_ = std::move(run);
  scene->encounter_ = encounter;
  scene->coopMode_ = true;
  scene->coopHost_ = isHost;
  scene->localPlayer_ = isHost ? 0 : 1;
  scene->coopSeed_ = seed;
  scene->preview_ = false;
  scene->prepareBattle();
  scene->scheduleUpdate();
  return scene;
}  

void BattleScene::setupCoopCombat() {
  auto& session = coop::CoopSession::instance();
  if (coopHost_) {
    loading_ = ui::board(this,
                         encounter_ == Encounter::Boss ? art::BossBattle
                                                       : art::Battle,
                         145);
    ui::panel(loading_, {376, 285, 528, 130}, ui::Panel, ui::Bronze, 12);
    ui::text(loading_, "等待队友准备", 640, 329, 30, ui::Gold, true);
    ui::text(loading_, "队友传送牌组后将自动开始战斗", 640, 374, 19, ui::Ink,
             true);
  } else {
    loading_ = ui::board(this,
                         encounter_ == Encounter::Boss ? art::BossBattle
                                                       : art::Battle,
                         145);
    ui::panel(loading_, {376, 285, 528, 130}, ui::Panel, ui::Bronze, 12);
    ui::text(loading_, "正在向房主发送牌组", 640, 329, 30, ui::Gold, true);
    ui::text(loading_, "等待房主确认后开始战斗", 640, 374, 19, ui::Ink, true);
    schedule([this](float) { sendCoopBattleReady(); }, 0.3f, CC_REPEAT_FOREVER,
             0.3f, "coop-ready");
  }
}

bool BattleScene::canCoopActLocally() const {
  if (!coop_ || coopPending_ || coopDisconnected_) return false;
  if (coop_->won() || coop_->lost()) return false;
  const auto owner = coop_->turnOwner();
  return (localPlayer_ == 0 && owner == coop::CoopCombat::TurnOwner::P1) ||
         (localPlayer_ == 1 && owner == coop::CoopCombat::TurnOwner::P2);
}

bool BattleScene::canPlayerPay(std::size_t index) const {
  if (coopMode_)
    return coop_ && coop_->canPay(localPlayer_, index);
  return combat_.canPay(index);
}

void BattleScene::coopHostSwitchToP2() {
  coop_->advanceToPlayer(1);
  combat_ = coop_->makeViewForPlayer(localPlayer_);
  broadcastCoopState();
  selected_ = -1;
  hovered_ = -1;
  message_.clear();
  locked_ = true;               // Host 不能操作，等待 P2
  showTurnBanner("P2 回合 · 等待队友");
  refresh();
}

void BattleScene::coopHostEndP2Turn() {
  // 1) 敌方阶段开始（遗物指环护盾）
  const auto phase = coop_->startEnemyPhase();
  if (phase.ringShield > 0) {
    flashRelic(Relic::GuardianRing);
    const auto player = impactPoint(-1);
    motion_.fire(Impact::Ward, player, player);
    motion_.number("护盾 +" + std::to_string(phase.ringShield),
                   player + Vec2(0, 27), Color3B(149, 214, 255));
    addLog("守护指环 · 护盾 +" + std::to_string(phase.ringShield));
  }

  // 2) 敌人毒伤
  bool poison_tick = false;
  for (std::size_t i = 0; i < combat_.unitCount; ++i) {
    const auto tick = coop_->tickEnemyPoison(i);
    if (tick.damage <= 0) continue;
    poison_tick = true;
    const auto at = impactPoint(static_cast<int>(i));
    motion_.fire(Impact::Poison, at, at);
    motion_.number("毒伤 -" + std::to_string(tick.damage), at + Vec2(0, 24),
                   Color3B(167, 235, 103));
  }
  combat_ = coop_->makeViewForPlayer(localPlayer_);
  updateActorStatus();
  refresh();
  if (coop_->won()) {
    broadcastCoopState();
    queue(0.4f, [this] { queueVictory(); });
    return;
  }

  // 3) 逐个敌人行动
  for (std::size_t i = 0; i < combat_.unitCount; ++i) {
    if (combat_.units[i].hp <= 0) continue;
    const int target = coop_->chooseEnemyTarget(i);
    const auto beforeHp = coop_->player(target).hp;
    const auto beforeShield = coop_->player(target).shield;
    const auto beforeWeak = coop_->player(target).weak;
    const auto beforeVuln = coop_->player(target).vulnerable;
    const auto beforeShieldUsed = beforeShield;
    const auto act = coop_->actEnemyStep(i, target);
    combat_ = coop_->makeViewForPlayer(localPlayer_);

    // 简化：对敌人意图的动画按类型播放
    const auto origin = impactPoint(static_cast<int>(i));
    const auto player = impactPoint(-1);
    switch (act.intent.type) {
      case IntentType::Defend:
        motion_.fire(Impact::Ward, origin, origin);
        break;
      case IntentType::Charge:
        addLog("巨锤蓄力 · 下回合重砸");
        break;
      case IntentType::Vulnerable:
        motion_.fire(Impact::Enemy, origin, player);
        addLog("易伤");
        break;
      case IntentType::Weaken:
        motion_.fire(Impact::Enemy, origin, player);
        addLog("虚弱");
        break;
      case IntentType::Slam:
      case IntentType::HeavyAttack:
      case IntentType::Attack: {
        const auto hit = act.hit;
        if (hit.blocked > 0) motion_.fire(Impact::Ward, player, player);
        if (hit.damage > 0) {
          motion_.fire(act.intent.type == IntentType::Slam ? Impact::Hammer
                        : act.intent.type == IntentType::HeavyAttack
                            ? Impact::Heavy
                            : Impact::Enemy,
                       origin, player);
          motion_.playerDamaged();
          receiveHit(-1, combat_.hp <= 0);
        }
        motion_.number(hit.damage > 0 ? "-" + std::to_string(hit.damage)
                                       : "格挡",
                       player + Vec2(0, 30),
                       hit.damage > 0 ? ui::Rose : Color3B(148, 217, 255));
        break;
      }
    }
    updateActorStatus();
    refresh();
    if (coop_->lost()) {
      broadcastCoopState();
      if (heroActor_) heroActor_->setExpression(ActorSprite::Expression::Defeat);
      queue(0.8f, [this] { openResult(false); });
      return;
    }
  }
  if (coop_->lost()) {
    broadcastCoopState();
    if (heroActor_) heroActor_->setExpression(ActorSprite::Expression::Defeat);
    queue(0.8f, [this] { openResult(false); });
    return;
  }

  // 4) 下一回合
  coop_->nextRound();
  combat_ = coop_->makeViewForPlayer(localPlayer_);
  broadcastCoopState();
  selected_ = -1;
  locked_ = false;    // Host 是 P1，直接可操作
  showTurnBanner("第 " + std::to_string(combat_.round) +
                 " 回合 · P1 行动");
  refresh();
}

void BattleScene::broadcastCoopState() {
  if (!coop_ || !net::NetSession::instance().isConnected()) return;
  net::NetSession::instance().send(coop_->makeStateMessage());
}

void BattleScene::sendCoopBattleReady() {
  net::NetMessage msg;
  msg.type = "BATTLE_READY";
  if (run_) {
    msg.fields["HERO"] = std::to_string(static_cast<int>(run_->hero()));
    msg.fields["HP"] = std::to_string(run_->hp());
    msg.fields["MAXHP"] = std::to_string(run_->maxHp());
    msg.fields["WINS"] = std::to_string(run_->wins());

    std::ostringstream deckOut;
    const auto deck = run_->battleDeck();
    for (std::size_t i = 0; i < deck.size(); ++i) {
      if (i) deckOut << ',';
      deckOut << static_cast<int>(deck[i]) << ':'
              << (run_->upgradedDeckIndex() == i ? 1 : 0);
    }
    msg.fields["DECK"] = deckOut.str();

    // 遗物
    std::ostringstream relicOut;
    const auto relics = run_->equippedRelics();
    for (std::size_t i = 0; i < relics.size(); ++i) {
      if (i) relicOut << ',';
      relicOut << static_cast<int>(relics[i]);
    }
    msg.fields["RELICS"] = relicOut.str();
  }
  net::NetSession::instance().send(msg);
}

void BattleScene::pollCoopNetwork() {
  bool dirty = false;
  net::NetSession::Event event;
  while (net::NetSession::instance().pollEvent(event)) {
    if (event.kind == net::NetSession::Event::Kind::Message) {
      handleCoopMessage(event.message);
      dirty = true;
    } else if (event.kind == net::NetSession::Event::Kind::Disconnected) {
      coopDisconnected_ = true;
      coopNotice_ = "对方已断开连接";
      dirty = true;
    } else if (event.kind == net::NetSession::Event::Kind::Error) {
      coopDisconnected_ = true;
      coopNotice_ = event.text.empty() ? "网络错误" : event.text;
      dirty = true;
    }
  }
  if (dirty) {
    if (coopDisconnected_) {
      message_ = coopNotice_;
      locked_ = true;
      refresh();
    }
  }
}

void BattleScene::handleCoopMessage(const net::NetMessage& msg) {
  if (msg.type == "BYE") {
    coopDisconnected_ = true;
    coopNotice_ = "对方离开了房间";
    message_ = coopNotice_;
    locked_ = true;
    refresh();
    return;
  }

  if (msg.type == "RUN_SYNC") {
    if (!coopHost_) {
      if (!finished_ && coop_) {
        finished_ = true;
        run_->setBattleHealth(combat_.hp);
      }
      if (!run_) run_ = std::make_shared<RunState>(Hero::Guard);
      run_->importState(msg.fields, /*sharedOnly=*/true);
      const auto pageName = msg.get("PAGE");
      if (pageName == "Reward" || pageName == "Defeat")
        MainMenuScene::showResult(run_);
      else if (pageName == "Home")
        MainMenuScene::showHome(run_);
      else if (pageName == "Map")
        MainMenuScene::showMap(run_);
    }
    return;
  }

  if (coopHost_) {
    if (msg.type == "BATTLE_READY") {
      if (coop_) {
        broadcastCoopState();
        return;
      }
      auto& session = coop::CoopSession::instance();
      coop::CoopInput input;
      input.encounter = encounter_;
      input.difficulty = run_->difficulty();
      input.wins = run_->wins();

      const Hero guestHero =
          static_cast<Hero>(msg.getInt("HERO", static_cast<int>(Hero::Alchemist)));
      input.heroes = {session.localHero(), guestHero};
      input.hp = {run_->hp(), msg.getInt("HP", 70)};

      // Host 自己的牌组
      input.deck[0].clear();
      {
        const auto deck = run_->battleDeck();
        const auto up = run_->upgradedDeckIndex();
        for (std::size_t i = 0; i < deck.size(); ++i) {
          input.deck[0].push_back({deck[i], up && *up == i});
        }
      }
      input.upgradedIndex[0] = run_->upgradedDeckIndex();
      input.relics[0] = run_->equippedRelics();

      // Guest 牌组
      input.deck[1].clear();
      {
        const auto text = msg.get("DECK");
        std::size_t start = 0;
        while (start <= text.size()) {
          const auto end = text.find(',', start);
          const auto token = text.substr(
              start, end == std::string::npos ? std::string::npos : end - start);
          if (!token.empty()) {
            const auto colon = token.find(':');
            const int card = std::atoi(
                colon == std::string::npos ? token.c_str()
                                           : token.substr(0, colon).c_str());
            const bool upgraded =
                colon != std::string::npos &&
                std::atoi(token.substr(colon + 1).c_str()) != 0;
            input.deck[1].push_back({static_cast<Card>(card), upgraded});
          }
          if (end == std::string::npos) break;
          start = end + 1;
        }
      }
      input.relics[1].clear();
      {
        const auto text = msg.get("RELICS");
        std::size_t start = 0;
        while (start <= text.size()) {
          const auto end = text.find(',', start);
          const auto token = text.substr(
              start, end == std::string::npos ? std::string::npos : end - start);
          if (!token.empty())
            input.relics[1].push_back(
                static_cast<Relic>(std::atoi(token.c_str())));
          if (end == std::string::npos) break;
          start = end + 1;
        }
        if (input.relics[1].empty())
          input.relics[1] = ContentCatalog::equippedRelics(guestHero, input.wins);
      }

      coop_.emplace(input, coopSeed_);
      combat_ = coop_->makeViewForPlayer(localPlayer_);
      if (loading_) {
        loading_->removeFromParent();
        loading_ = nullptr;
      }
      openArena();
      broadcastCoopState();
      return;
    }
    if (!coop_) return;
    
    if (msg.type == "PLAY_CARD") {
      const int player = msg.getInt("PLAYER", -1);
      const int hand = msg.getInt("HAND", -1);
      const int target = msg.getInt("TARGET", -1);
      if (player == 1 &&
          coop_->turnOwner() == coop::CoopCombat::TurnOwner::P2) {
        if (hand >= 0 &&
            coop_->play(1, static_cast<std::size_t>(hand), target)) {
          combat_ = coop_->makeViewForPlayer(localPlayer_);
          message_.clear();
          broadcastCoopState();
          refresh();
          if (coop_->won()) {
            queue(0.68f, [this] { openResult(true); });
            return;
          }
          if (coop_->lost()) {
            queue(0.68f, [this] { openResult(false); });
            return;
          }
        } else {
          message_ = "访客出牌无效，已重新同步";
          broadcastCoopState();
          refresh();
        }
      }
      return;
    }
    if (msg.type == "END_TURN") {
      if (msg.getInt("PLAYER", -1) == 1 &&
          coop_->turnOwner() == coop::CoopCombat::TurnOwner::P2) {
        coopHostEndP2Turn();
      }
      return;
    }
    return;
  }

  if (msg.type == "STATE_SYNC") {
    const auto prevCombat = combat_;  

    if (!coop_) coop_.emplace();
    coop_->applyState(msg);
    combat_ = coop_->makeViewForPlayer(localPlayer_);
    coopPending_ = false;
    selected_ = -1;
    message_.clear();

    const auto owner = coop_->turnOwner();
    const bool myTurn =
        (localPlayer_ == 0 && owner == coop::CoopCombat::TurnOwner::P1) ||
        (localPlayer_ == 1 && owner == coop::CoopCombat::TurnOwner::P2);
    locked_ = !myTurn;

    if (loading_) {
      unschedule("coop-ready");
      loading_->removeFromParent();
      loading_ = nullptr;
      openArena();
      return;
    }
    // Guest 端根据前后状态差异播放动画
    if (!coopHost_) {
      for (std::size_t i = 0; i < combat_.unitCount; ++i) {
        const auto prevHp = prevCombat.units[i].hp;
        const auto curHp = combat_.units[i].hp;
        if (curHp < prevHp) {
          const auto at = impactPoint(static_cast<int>(i));
          motion_.fire(Impact::Blade, impactPoint(-1), at);
          motion_.number("-" + std::to_string(prevHp - curHp),
                         at + Vec2(0, 28), Color3B(255, 207, 140));
          receiveHit(static_cast<int>(i), curHp <= 0);
        }
        const auto prevPoison = prevCombat.units[i].poison;
        const auto curPoison = combat_.units[i].poison;
        if (curPoison > prevPoison) {
          const auto at = impactPoint(static_cast<int>(i));
          motion_.number("中毒 +" + std::to_string(curPoison - prevPoison),
                         at + Vec2(0, 48), Color3B(171, 243, 105));
        } else if (curPoison < prevPoison) {
          const auto at = impactPoint(static_cast<int>(i));
          const auto diff = prevPoison - curPoison;
          motion_.fire(Impact::Poison, at, at);
          motion_.number("毒伤 -" + std::to_string(diff),
                         at + Vec2(0, 24), Color3B(167, 235, 103));
        }
      }

      if (combat_.hp < prevCombat.hp) {
        const auto player = impactPoint(-1);
        motion_.playerDamaged();
        motion_.number("-" + std::to_string(prevCombat.hp - combat_.hp),
                       player + Vec2(0, 30), ui::Rose);
        receiveHit(-1, combat_.hp <= 0);
      } else if (combat_.hp > prevCombat.hp) {
        const auto player = impactPoint(-1);
        motion_.number("生命 +" + std::to_string(combat_.hp - prevCombat.hp),
                       player + Vec2(0, 47), Color3B(167, 244, 161));
      }

      if (combat_.shield > prevCombat.shield) {
        const auto player = impactPoint(-1);
        motion_.fire(Impact::Ward, player, player);
        motion_.number(
            "护盾 +" + std::to_string(combat_.shield - prevCombat.shield),
            player + Vec2(0, 27), Color3B(149, 214, 255));
      }
    }
    if (!coopHost_) {
      if (coop_->won()) {
        queue(0.68f, [this] { openResult(true); });
      } else if (coop_->lost()) {
        queue(0.68f, [this] { openResult(false); });
      }
    }
    updateActorStatus();
    refresh();
  }
}

void BattleScene::openResult(bool won) {
  if (finished_) return;
  finished_ = true;
  if (coopMode_) {
    finished_ = true;
    run_->setBattleHealth(combat_.hp);
    run_->resolveBattle(encounter_, won);

    if (coopHost_) {
      broadcastCoopState();

      net::NetMessage sync;
      sync.type = "RUN_SYNC";
      sync.fields = run_->exportState();
      sync.fields["PAGE"] = won ? "Reward" : "Defeat";
      net::NetSession::instance().send(sync);

      MainMenuScene::showResult(run_);
    }
    return;
  }

  run_->setBattleHealth(combat_.hp);
  if (!run_->resolveBattle(encounter_, won)) return;
  finished_ = true;
#if defined(DECKBUILDER_COMBAT_REPLAY)
  if (replay_) {
    if (!script_) recordReplay(won ? "won" : "lost");
    if (script_) {
      finishScriptedReplay(won);
      return;
    }
    Director::getInstance()->end();
    return;
  }
#endif
  if (statistics_) {
    if (auto summary = statistics_->finish(combat_))
      personal::recordBattle(run_, *summary);
  }
  if (preview_ && previewReturnRun_)
    MainMenuScene::showHome(previewReturnRun_);
  else
    MainMenuScene::showResult(run_);
}
}  // namespace deckbuilder
