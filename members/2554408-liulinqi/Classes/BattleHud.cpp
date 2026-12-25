#include <algorithm>
#include <cmath>
#include <iterator>

#include "2d/CCActionEase.h"
#include "2d/CCActionInstant.h"
#include "2d/CCActionInterval.h"
#include "2d/CCClippingRectangleNode.h"
#include "AdventureArt.h"
#include "BattleScene.h"
#include "CardView.h"
#include "MainMenuScene.h"
#include "platform/CCFileUtils.h"

namespace deckbuilder {
using cocos2d::BlendFunc;
using cocos2d::Color3B;
using cocos2d::Color4B;
using cocos2d::Color4F;
using cocos2d::DelayTime;
using cocos2d::DrawNode;
using cocos2d::EaseOut;
using cocos2d::FadeIn;
using cocos2d::FadeOut;
using cocos2d::FileUtils;
using cocos2d::Hide;
using cocos2d::Label;
using cocos2d::LayerColor;
using cocos2d::MoveBy;
using cocos2d::MoveTo;
using cocos2d::Node;
using cocos2d::ScaleTo;
using cocos2d::Sequence;
using cocos2d::Spawn;
using cocos2d::Vec2;

namespace {
void assign(Label* label, const std::string& text) {
  if (label->getString() != text) label->setString(text);
}

Node* layer(Node* parent, int order = 0) {
  auto* node = Node::create();
  parent->addChild(node, order);
  return node;
}

Color4F clear() { return Color4F(0, 0, 0, 0); }

constexpr float kCardWidth = 148.0f;
constexpr float kCardHeight = 208.0f;
constexpr float kHandLeft = 170.0f;
constexpr float kHandRight = 1038.0f;
constexpr float kHandCenter = (kHandLeft + kHandRight) * 0.5f;
constexpr float kHoverScale = 1.08f;
constexpr float kMaxFanAngle = 4.5f;
constexpr float kRadiansPerDegree = 0.01745329252f;
// Include the card's drop shadow and the outermost frame particles.
constexpr float kHandVisualHalfWidth = kCardWidth * 0.5f + 7.0f;
constexpr float kHandVisualHalfHeight = kCardHeight * 0.5f + 7.0f;

float handSpacing(float count) {
  return std::min(166.0f, (kHandRight - kHandLeft) / std::max(1.0f, count));
}

Vec2 handHalfBounds(float degrees, float scale) {
  const float radians = degrees * kRadiansPerDegree;
  const float c = std::abs(std::cos(radians)) * scale;
  const float s = std::abs(std::sin(radians)) * scale;
  return {kHandVisualHalfWidth * c + kHandVisualHalfHeight * s,
          kHandVisualHalfWidth * s + kHandVisualHalfHeight * c};
}

float handBaseScale(float count) {
  const float hover_span = 2.0f * handHalfBounds(kMaxFanAngle, kHoverScale).x;
  return std::min(1.0f, (handSpacing(count) - 2.0f) / hover_span);
}

void containHandCard(Node* node) {
  const auto bounds = handHalfBounds(node->getRotation(), node->getScale());
  const auto position = node->getPosition();
  node->setPosition(
      std::clamp(position.x, kHandLeft + bounds.x, kHandRight - bounds.x),
      std::max(position.y, 12.0f + bounds.y));
}

void assignBoxed(Label* label, const std::string& text, float width,
                 float height, float size) {
  if (label->getString() == text) return;
  label->setString(text);
  ui::fitBoxedLabel(label, width, height, size);
}
constexpr float kFanDuration = 0.57f;
constexpr float kFanStagger = 0.065f;
const Vec2 kOpeningStack(kHandCenter, 106.0f);
constexpr std::array<const char*, 7> kIntentTitles{
    "攻击 ", "重击 ", "架盾 ", "易伤 ", "虚弱 ", "举锤 → ", "重砸 "};
const std::array<Color3B, 7> kIntentColors{ui::Rose,
                                           Color3B(255, 168, 106),
                                           Color3B(138, 199, 254),
                                           Color3B(249, 153, 168),
                                           Color3B(211, 170, 251),
                                           Color3B(247, 193, 104),
                                           Color3B(255, 123, 90)};
constexpr std::array<const char*, 7> kIntentIcons{
    art::Attack, art::HeavyAttack,  art::Defend,    art::Health,
    art::Weaken, art::HammerCharge, art::HammerSlam};
}  // namespace

void BattleScene::buildHud() {
  hud_ = layer(board_, 2);
  ui::panel(hud_, {20, 14, 1240, 63}, ui::Panel, ui::Bronze, 10);
  ui::artwork(hud_, art::heroAvatar(displayHero()), {29, 20, 50, 50});
  if (!preview_) {
    const Hero hero = displayHero();
    const auto& face = art::heroFace(hero);
    ActorSprite::ExpressionPaths expressions;
    for (std::size_t i = 0; i < expressions.size(); ++i) {
      expressions[i] =
          art::heroExpression(hero, static_cast<ActorSprite::Expression>(i));
    }
    portrait_ = ActorSprite::createActor(art::heroFull(hero), {29, 20, 50, 50},
                                         false, expressions, face);
    if (portrait_) {
      auto* clip = cocos2d::ClippingRectangleNode::create(
          cocos2d::Rect(29, ui::Height - 70, 50, 50));
      ui::panel(clip, {29, 20, 50, 50}, Color4F(0.04f, 0.06f, 0.08f, 1.0f),
                ui::Edge, 5);
      clip->addChild(portrait_, 1);
      if (FileUtils::getInstance()->isFileExist(art::expressionStrip(hero))) {
        portrait_strip_ = cocos2d::Sprite::create(art::expressionStrip(hero));
        if (portrait_strip_) clip->addChild(portrait_strip_, 2);
      }
      hud_->addChild(clip, 1);
      updatePortrait();
    }
  }
  ui::text(hud_, ContentCatalog::hero(displayHero()).name, 91, 45, 23,
           ui::Gold, false);
  for (std::size_t i = 0; i < relics_.size(); ++i) {
    const auto relic = relics_[i];
    const auto id = static_cast<std::size_t>(relic);
    const float x = 225.0f + static_cast<float>(i) * 50.0f;
    ui::panel(hud_, {x, 24, 42, 42}, ui::Raised, ui::Edge, 8);
    auto* icon = layer(hud_, 1);
    icon->setPosition(x + 21.0f, ui::Height - 45.0f);
    const char* path = art::relicIcon(relic);
    if (!FileUtils::getInstance()->isFileExist(path)) path = art::Shield;
    ui::artwork(icon, path, {-16.0f, ui::Height - 16.0f, 32.0f, 32.0f});
    auto* flash =
        ui::artwork(icon, path, {-16.0f, ui::Height - 16.0f, 32.0f, 32.0f});
    if (flash) {
      flash->setBlendFunc(BlendFunc::ADDITIVE);
      flash->setColor(ui::Gold);
      flash->setOpacity(0);
      flash->setTag(1);
    }
    relic_icons_[id] = icon;
    ui::hitArea(hud_, {x, 24, 42, 42},
                [this, relic, x] { toggleRelicDescription(relic, x); });
  }
  ui::text(hud_, "遗物 " + std::to_string(relics_.size()) + "/3", 378, 45, 15,
           ui::Muted);
  ui::artwork(hud_, art::Turn, {469, 30, 27, 28});
  roundLabel_ = ui::text(hud_, "回合", 508, 45, 21);
  if (!preview_) {
    ui::button(
        hud_, {674, 27, 106, 38}, "战斗规则", [this] { showRules(); }, false,
        17);
    ui::panel(hud_, {793, 29, 130, 34}, ui::Raised, ui::Bronze, 7);
    ui::text(hud_, ContentCatalog::difficulty(combat_.difficulty).name, 858, 45, 19, ui::Gold, true);
  }
  ui::button(
      hud_, {966, 26, 113, 40}, "查看牌组", [this] { showDeck(); }, false, 18);
  ui::button(
      hud_, {1094, 26, 146, 40}, preview_ ? "主菜单" : "返回地图",
      [this] {
        if (locked_ || finished_) return;
        if (preview_)
          MainMenuScene::showHome(previewReturnRun_);
        else {
          run_->setBattleHealth(combat_.hp);
          if (run_->retreat(encounter_)) MainMenuScene::showMap(run_);
        }
      },
      false, 18);

  buildUnitHud(playerHud_, HeroX, -1);
  enemyHud_.resize(enemies_.size());
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    buildUnitHud(enemyHud_[i], enemyCenter(i, enemies_.size()),
                 static_cast<int>(i));
  }

  logPanel_ = layer(hud_);
  ui::panel(logPanel_, {22, 107, 204, 163}, ui::Panel, ui::Edge, 8);
  ui::panel(hud_, {22, 95, 204, 40}, ui::Panel, ui::Edge, 8);
  ui::text(hud_, "战斗日志", 34, 114, 18, ui::Muted);
  ui::panel(hud_, {145, 101, 69, 28}, ui::Raised, ui::Bronze, 8);
  logButtonLabel_ = ui::text(hud_, "收起", 179.5f, 115, 14, ui::Ink, true);
  ui::hitArea(hud_, {145, 101, 69, 28}, [this] {
    logOpen_ = !logOpen_;
    refresh();
  });
  for (std::size_t i = 0; i < logLabels_.size(); ++i) {
    logLabels_[i] =
        ui::text(logPanel_, " ", 34, 149 + static_cast<float>(i) * 20.0f, 14);
  }
  buildTeammateHud();
  if (!preview_) {
    ui::panel(hud_, {22, 379, 204, 60}, ui::Panel, ui::Edge, 8);
    ui::text(hud_, "中毒和毒爆绕过敌盾", 34, 396, 14, ui::Jade);
    ui::text(hud_,
             displayHero() == Hero::Guard ? "换回合最多保留 12 盾"
                                         : "换回合时护盾清零",
             34, 420, 14, ui::Muted);
  }

  hintPanel_ = layer(hud_);
  ui::panel(hintPanel_, {462, 334, 316, 54}, ui::Panel, ui::Bronze, 8);
  hintTitle_ =
      ui::boxedLabel(hintPanel_, " ", {474, 339, 292, 22}, 20, ui::Gold, true);
  hintDetail_ =
      ui::boxedLabel(hintPanel_, " ", {474, 363, 292, 20}, 15, ui::Ink, true);

  ui::panel(hud_, {22, 523, 135, 164}, ui::Panel, ui::Bronze, 10);
  ui::artwork(hud_, art::Energy, {35, 537, 40, 46});
  energyLabel_ = ui::boxedLabel(hud_, "0", {77, 538, 72, 36}, 27, ui::Gold);
  ui::text(hud_, "能量", 82, 584, 16, ui::Muted);
  ui::line(hud_, 36, 605, 142, 605, ui::Edge, 0.7f);
  drawLabel_ = ui::text(hud_, "抽牌", 40, 629, 18);
  discardLabel_ = ui::text(hud_, "弃牌", 40, 658, 18);

  turnButton_ = layer(hud_);
  ui::button(
      turnButton_, {1050, 582, 183, 59}, "结束回合", [this] { endTurn(); },
      true);
  turnBusy_ = layer(hud_);
  ui::panel(turnBusy_, {1050, 582, 183, 59}, ui::Panel, ui::Edge, 10);
  turn_busy_label_ =
      ui::text(turnBusy_, "动作结算中", 1141, 612, 21, ui::Muted, true);

  handFaces_.reserve(7);
  for (std::size_t slot = 0; slot < 7; ++slot) {
    auto* node = layer(hud_, 2);
    node->setVisible(false);
    auto* content = layer(node);
    content->setPosition(-kCardWidth * 0.5f, kCardHeight * 0.5f - ui::Height);
    auto* illustration = layer(content);
    auto* selected = layer(content, 1);
    auto* dim = layer(content, 2);
    ui::panel(dim, {0, 0, kCardWidth, kCardHeight},
              Color4F(0.015f, 0.027f, 0.043f, 0.38f), clear(), 10);
    auto* glow = DrawNode::create();
    glow->setBlendFunc(BlendFunc::ADDITIVE);
    node->addChild(glow, 3);
    ui::hitArea(content, {0, 0, kCardWidth, kCardHeight}, [this, slot] {
      const int index = handFaces_[slot].handIndex;
      if (index >= 0) selectCard(static_cast<unsigned>(index));
    });
    handFaces_.push_back({node, illustration, selected, dim, glow});
  }
}

void BattleScene::flashRelic(Relic relic) {
  const auto index = static_cast<std::size_t>(relic);
  if (index >= relic_icons_.size() || !relic_icons_[index]) return;
  auto* icon = relic_icons_[index];
  icon->stopAllActions();
  icon->setScale(1.0f);
  icon->runAction(Sequence::create(
      EaseOut::create(ScaleTo::create(0.11f, 1.28f), 2.0f),
      EaseOut::create(ScaleTo::create(0.29f, 1.0f), 2.0f), nullptr));
  if (auto* flash = icon->getChildByTag(1)) {
    flash->stopAllActions();
    flash->setOpacity(190);
    flash->runAction(FadeOut::create(0.35f));
  }
}

void BattleScene::closeRelicDescription() {
  if (!relic_description_) return;
  relic_description_->removeFromParent();
  relic_description_ = nullptr;
  selected_relic_.reset();
}

void BattleScene::toggleRelicDescription(Relic relic, float icon_x) {
  if (deckOpen_ || rules_ || finished_) return;
  const bool closing = selected_relic_ == relic;
  closeRelicDescription();
  if (closing) return;

  const auto [name, effect, timing] = ContentCatalog::relicInfo(relic, combat_.difficulty);
  selected_relic_ = relic;
  relic_description_ = layer(hud_, 8);
  constexpr float kPopupWidth = 388.0f;
  const ui::Box popup{
      std::clamp(icon_x - 8, 20.0f, ui::Width - kPopupWidth - 20.0f), 79,
      kPopupWidth, 122};
  ui::panel(relic_description_, popup, ui::Panel, ui::Bronze, 10);
  const float left = popup.x + 16;
  const float width = popup.w - 32;
  ui::boxedLabel(relic_description_, name, {left, 89, width, 26}, 23, ui::Gold);
  ui::boxedLabel(relic_description_, effect, {left, 120, width, 43}, 16,
                 ui::Ink, false, true);
  ui::boxedLabel(relic_description_, timing, {left, 167, width, 24}, 14,
                 ui::Muted);
  ui::hitArea(relic_description_, popup, [] {});
}

void BattleScene::showTurnBanner(const std::string& title) {
  constexpr float kWidth = 348.0f;
  constexpr float kHeight = 47.0f;
  if (!turn_banner_) {
    turn_banner_ = layer(this, 8);
    turn_banner_->setCascadeOpacityEnabled(true);
    auto* edge =
        LayerColor::create(Color4B(152, 119, 66, 220), kWidth, kHeight);
    turn_banner_->addChild(edge);
    auto* fill = LayerColor::create(Color4B(15, 20, 31, 246), kWidth - 3.0f,
                                    kHeight - 3.0f);
    fill->setPosition(1.5f, 1.5f);
    turn_banner_->addChild(fill);
    banner_title_ = ui::text(turn_banner_, title, kWidth * 0.5f,
                             ui::Height - kHeight * 0.5f, 21, ui::Gold, true);
  }
  assign(banner_title_, title);
  const bool legendary = title.find("绝世") != std::string::npos ||
                         title.find("军团之王") != std::string::npos ||
                         title.find("生化危机") != std::string::npos;
  banner_title_->setTextColor(
      Color4B(legendary ? Color3B(255, 175, 109) : ui::Gold));
  turn_banner_->getChildren().at(1)->setColor(legendary ? Color3B(116, 24, 32)
                                                        : Color3B(15, 20, 31));
  const Vec2 center((ui::Width - kWidth) * 0.5f, ui::Height - 194.0f);
  turn_banner_->stopAllActions();
  turn_banner_->setVisible(true);
  turn_banner_->setPosition(center - Vec2(132.0f, 0.0f));
  turn_banner_->setOpacity(0);
  turn_banner_->runAction(Sequence::create(
      Spawn::create(EaseOut::create(MoveTo::create(0.21f, center), 2.5f),
                    FadeIn::create(0.21f), nullptr),
      DelayTime::create(0.50f),
      Spawn::create(MoveBy::create(0.24f, Vec2(116.0f, 0.0f)),
                    FadeOut::create(0.24f), nullptr),
      Hide::create(), nullptr));
}

void BattleScene::buildTeammateHud() {
  teammate_panel_ = layer(hud_);
  ui::panel(teammate_panel_, {22, 281, 204, 88}, ui::Panel, ui::Bronze, 8);
  for (std::size_t i = 0; i < teammate_avatars_.size(); ++i) {
    const Hero hero = i == 0 ? Hero::Guard : Hero::Alchemist;
    teammate_avatars_[i] =
        ui::artwork(teammate_panel_, art::heroAvatar(hero), {30, 296, 47, 47});
  }
  teammate_name_ = ui::text(teammate_panel_, "P2", 83, 296, 15, ui::Gold);
  teammate_hud_.bar = DrawNode::create();
  teammate_panel_->addChild(teammate_hud_.bar);
  teammate_hud_.x = 85.0f;
  teammate_hud_.y = 316.0f;
  teammate_hud_.width = 80.0f;
  teammate_hud_.hp = ui::text(teammate_panel_, "0/0", 172, 316, 13);
  ui::artwork(teammate_panel_, art::Shield, {84, 330, 17, 18});
  teammate_shield_ = ui::text(teammate_panel_, "0", 105, 340, 14, ui::Jade);
  ui::artwork(teammate_panel_, art::Energy, {151, 329, 17, 19});
  teammate_energy_ = ui::text(teammate_panel_, "0/0", 174, 340, 14, ui::Gold);
  if (preview_) ui::text(teammate_panel_, "演示数据", 84, 357, 11, ui::Muted);
}

void BattleScene::setTeammateStatus(std::optional<TeammateStatus> status) {
  if (!status || !teammate_ || status->hero != teammate_->hero)
    teammate_hud_.health_initialized = false;
  teammate_ = status;
  if (teammate_panel_) renderTeammate();
}

void BattleScene::renderTeammate() {
  teammate_panel_->setVisible(teammate_.has_value());
  if (!teammate_) return;
  const auto& status = *teammate_;
  const bool guard = status.hero == Hero::Guard;
  if (teammate_avatars_[0]) teammate_avatars_[0]->setVisible(guard);
  if (teammate_avatars_[1]) teammate_avatars_[1]->setVisible(!guard);
  assign(teammate_name_,
         std::string("P2  ") + ContentCatalog::hero(status.hero).name);
  assign(teammate_hud_.hp,
         std::to_string(status.hp) + "/" + std::to_string(status.max_hp));
  assign(teammate_shield_, std::to_string(status.shield));
  assign(teammate_energy_, std::to_string(status.energy) + "/" +
                               std::to_string(status.max_energy));
  setHealth(teammate_hud_, status.hp, status.max_hp);
}

void BattleScene::updatePortrait() {
  if (!portrait_ || !heroActor_) return;
  const auto expression = heroActor_->expression();
  if (portrait_expression_ == expression) return;
  portrait_expression_ = expression;
  portrait_->setExpression(expression);
  portrait_->frameFace(Vec2(54, ui::Height - 45), 50.0f);
  if (portrait_strip_) {
    using Expression = ActorSprite::Expression;
    int column = 0;
    switch (expression) {
      case Expression::Attack:
        column = 1;
        break;
      case Expression::Hurt:
      case Expression::LowHp:
        column = 2;
        break;
      case Expression::Guard:
      case Expression::Victory:
        column = 3;
        break;
      case Expression::Defeat:
        column = 4;
        break;
      case Expression::Idle:
        break;
    }
    const auto size = portrait_strip_->getTexture()->getContentSize();
    const float tile = size.width / 5.0f;
    const float cut = tile * 0.70f;
    portrait_strip_->setTextureRect(
        cocos2d::Rect(tile * (static_cast<float>(column) + 0.62f) - cut * 0.5f,
                      size.height * 0.12f, cut, cut));
    portrait_strip_->setScale(50.0f / cut);
    portrait_strip_->setPosition(54, ui::Height - 45);
    portrait_->setVisible(false);
  }
}

void BattleScene::buildUnitHud(UnitHud& hud, float x, int target) {
  const bool player = target < 0;
  auto* base = layer(hud_);
  const ui::Box plate =
      player ? ui::Box{x - 118, 417, 236, 43} : ui::Box{x - 121, 411, 242, 53};
  ui::panel(base, plate, ui::Panel, ui::Edge, 8);
  hud.highlight = layer(base, 1);
  ui::panel(hud.highlight, plate, clear(), Color4F(ui::Jade), 8);
  ui::footing(markers_, x, ArenaFloor - 2,
              encounter_ == Encounter::Boss && !player ? 249.0f : 175.0f,
              false);
  hud.floorGlow = layer(markers_);
  ui::footing(hud.floorGlow, x, ArenaFloor - 2,
              encounter_ == Encounter::Boss && !player ? 249.0f : 175.0f, true);
  hud.bar = DrawNode::create();
  base->addChild(hud.bar);
  hud.x = player ? x - 24.0f : x - 109.0f;
  hud.y = player ? 437.0f : 448.0f;
  hud.width = player ? 79.0f : 100.0f;

  if (player) {
    ui::artwork(base, art::Health, {x - 110, 425, 23, 23});
    hud.hp = ui::boxedLabel(base, "0/0", {x - 81, 426, 51, 22}, 17, ui::Ink);
    ui::artwork(base, art::Shield, {x + 63, 425, 24, 24});
    hud.status = ui::boxedLabel(base, "0", {x + 89, 426, 25, 22}, 17, ui::Jade);
    hud.extra_status =
        ui::text(base, "", x + 21, 404, 15, Color3B(249, 153, 168));
    weakness_label_ =
        ui::text(base, " ", x - 110.0f, 404, 15, Color3B(211, 170, 251));
  } else {
    hud.name = ui::boxedLabel(base, enemies_[target].name,
                              {x - 109, 414, 167, 21}, 18, ui::Ink);
    hud.hp = ui::boxedLabel(base, "0/0", {x - 2, 438, 63, 18}, 16, ui::Ink);
    hud.poisonIcon = ui::artwork(base, art::Poison, {x + 69, 436, 18, 18});
    hud.status = ui::boxedLabel(base, "0", {x + 89, 436, 25, 20}, 16, ui::Jade);
    hud.extra_icon = ui::artwork(base, art::Shield, {x + 69, 414, 18, 18});
    hud.extra_status =
        ui::boxedLabel(base, "0", {x + 89, 413, 25, 20}, 14, ui::Jade);
    hud.ailments = ui::boxedLabel(base, " ", {x - 108, 388, 215, 20}, 15,
                                  Color3B(236, 171, 123));
    hud.intentPanel = layer(hud_);
    ui::panel(hud.intentPanel, {x - 87, 91, 174, 40}, ui::Panel, ui::Bronze, 8);
    for (std::size_t i = 0; i < kIntentIcons.size(); ++i) {
      const char* path = kIntentIcons[i];
      auto* glyph = layer(hud.intentPanel);
      hud.intent_icons[i] = glyph;
      if (FileUtils::getInstance()->isFileExist(path)) {
        if (auto* sprite = ui::artwork(glyph, path, {x - 64, 96, 28, 28})) {
          sprite->setColor(kIntentColors[i]);
        }
      } else if (i == static_cast<std::size_t>(IntentType::Weaken)) {
        const Color4F color(kIntentColors[i]);
        ui::line(glyph, x - 62, 102, x - 51, 112, color, 2.0f);
        ui::line(glyph, x - 51, 112, x - 40, 102, color, 2.0f);
        ui::line(glyph, x - 62, 111, x - 51, 121, color, 2.0f);
        ui::line(glyph, x - 51, 121, x - 40, 111, color, 2.0f);
      } else if (i >= static_cast<std::size_t>(IntentType::Charge)) {
        const Color4F color(kIntentColors[i]);
        const bool slam = i == static_cast<std::size_t>(IntentType::Slam);
        ui::line(glyph, x - 60, slam ? 102.0f : 119.0f, x - 44,
                 slam ? 116.0f : 103.0f, color, 2.0f);
        ui::line(glyph, x - 49, slam ? 121.0f : 97.0f, x - 38,
                 slam ? 110.0f : 109.0f, color, 3.6f);
      } else {
        const Color4F color(kIntentColors[i]);
        ui::line(glyph, x - 63, 119, x - 45, 101, color, 2.0f);
        ui::line(glyph, x - 55, 121, x - 38, 104, color, 2.0f);
      }
    }
    hud.poisonForecast =
        ui::artwork(hud.intentPanel, art::Poison, {x - 64, 96, 28, 28});
    hud.intent = ui::boxedLabel(hud.intentPanel, "攻击", {x - 26, 99, 104, 24},
                                17, ui::Rose);
  }
  const float reach = player ? 124.0f : enemies_.size() == 1 ? 158.0f : 124.0f;
  hud.target = layer(hud_);
  ui::hitArea(hud.target,
              {x - reach, player ? 104.0f : 132.0f, reach * 2,
               player ? 357.0f : 332.0f},
              [this, target] { playCard(target); });
}

void BattleScene::renderIntent(UnitHud& hud, EnemyIntent intent,
                               bool poison_finishes) {
  const auto index = static_cast<std::size_t>(intent.type);
  for (std::size_t i = 0; i < hud.intent_icons.size(); ++i) {
    if (hud.intent_icons[i])
      hud.intent_icons[i]->setVisible(!poison_finishes && i == index);
  }
  if (hud.poisonForecast) hud.poisonForecast->setVisible(poison_finishes);
  if (poison_finishes) {
    assignBoxed(hud.intent, "毒伤可击溃", 104, 24, 17);
    hud.intent->setTextColor(Color4B(ui::Jade));
    return;
  }
  const char* title =
      intent.enraged
          ? (intent.type == IntentType::Slam ? "二阶锤砸 " : "狂暴重击 ")
          : kIntentTitles[index];
  const bool debuff = intent.type == IntentType::Weaken ||
                      intent.type == IntentType::Vulnerable;
  const char* suffix = debuff ? " 回合" : "";
  assignBoxed(hud.intent,
              std::string(title) + std::to_string(intent.amount) + suffix, 104,
              24, 17);
  hud.intent->setTextColor(Color4B(kIntentColors[index]));
}

void BattleScene::setHealth(UnitHud& hud, int hp, int max_hp) {
  const float next =
      max_hp > 0
          ? std::clamp(static_cast<float>(hp) / static_cast<float>(max_hp),
                       0.0f, 1.0f)
          : 0.0f;
  if (hud.health_initialized && next == hud.health) return;
  if (!hud.health_initialized || next > hud.health) {
    hud.trail = next;
    hud.trail_delay = 0.0f;
  } else {
    hud.trail = std::max(hud.health, hud.trail);
    hud.trail_delay = 0.14f;
  }
  hud.health = next;
  hud.health_initialized = true;
  drawHealth(hud);
}

void BattleScene::tickHealth(UnitHud& hud, float dt) {
  if (!hud.health_initialized || hud.trail <= hud.health) return;
  if (hud.trail_delay > 0.0f) {
    hud.trail_delay -= dt;
    return;
  }
  hud.trail = hud.health + (hud.trail - hud.health) * std::exp(-4.1f * dt);
  if (hud.trail - hud.health < 0.003f) hud.trail = hud.health;
  drawHealth(hud);
}

void BattleScene::drawHealth(const UnitHud& hud) {
  constexpr float cap = 4.5f;
  const Vec2 start(hud.x + cap, ui::Height - hud.y);
  const Vec2 end(hud.x + hud.width - cap, ui::Height - hud.y);
  hud.bar->clear();
  hud.bar->drawSegment(start, end, cap + 1.6f, ui::Edge);
  hud.bar->drawSegment(start, end, cap + 0.3f, Color4F(0.08f, 0.10f, 0.12f, 1));
  if (hud.trail > hud.health) {
    hud.bar->drawSegment(start, start.lerp(end, hud.trail), cap,
                         Color4F(1.0f, 0.86f, 0.62f, 1));
  }
  if (hud.health > 0.0f) {
    hud.bar->drawSegment(start, start.lerp(end, hud.health), cap,
                         Color4F(0.73f, 0.235f, 0.28f, 1));
  }
}

void BattleScene::render() {
  if (!hud_) buildHud();
  hud_->setVisible(!deckOpen_ && !rules_);
  if (rules_) return;
  if (deckOpen_) {
    if (!deckOverlay_) {
      deckOverlay_ = layer(board_, 6);
      renderDeck(deckOverlay_);
    }
    return;
  }
  if (deckOverlay_) {
    deckOverlay_->removeFromParent();
    deckOverlay_ = nullptr;
  }

  const bool hasSelection = selected_ >= 0;
  const bool enemyTarget =
      hasSelection &&
      cardInfo(combat_.hand[static_cast<std::size_t>(selected_)].card)
          .targetsEnemy;
  const bool selfTarget =
      hasSelection &&
      combat_.canTargetSelf(static_cast<std::size_t>(selected_));
  assign(roundLabel_, "第 " + std::to_string(run_->wins() + 1) +
                          " 战  ·  回合 " + std::to_string(combat_.round));
  assignBoxed(energyLabel_,
              solo::energyText(combat_.energy) + "/" +
                  std::to_string(combat_.maxEnergy),
              72, 36, 27);
  assign(drawLabel_, "抽牌  " + std::to_string(combat_.draw.size()));
  assign(discardLabel_, "弃牌  " + std::to_string(combat_.discard.size()));

  const auto updateFocus = [](UnitHud& hud, bool highlight, bool canTarget) {
    hud.highlight->setVisible(highlight);
    hud.floorGlow->setVisible(highlight);
    hud.target->setVisible(canTarget);
  };
  updateFocus(playerHud_, selfTarget, !locked_);
  assignBoxed(playerHud_.hp,
              std::to_string(combat_.hp) + "/" + std::to_string(combat_.maxHp),
              51, 22, 17);
  assignBoxed(playerHud_.status, std::to_string(combat_.shield), 25, 22, 17);
  setHealth(playerHud_, combat_.hp, combat_.maxHp);
  assign(playerHud_.extra_status,
         "易伤 " + std::to_string(combat_.vulnerable) + " 回合");
  assign(weakness_label_, "虚弱 " + std::to_string(combat_.weak) + " 回合");
  weakness_label_->setVisible(combat_.weak > 0);
  playerHud_.extra_status->setVisible(combat_.vulnerable > 0);
  renderTeammate();

  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    const auto& enemy = combat_.units[i];
    auto& hud = enemyHud_[i];
    const bool alive = enemy.hp > 0;
    updateFocus(hud, alive && enemyTarget, alive && !locked_);
    hud.intentPanel->setVisible(alive && !enemy.acted);
    if (alive && !enemy.acted) {
      int tick_damage = 0;
      if (coopMode_ && coop_)
        tick_damage = coop_->forecastPoison(enemy).damage;
      else
        tick_damage = combat_.forecastPoison(enemy).damage;
      renderIntent(hud, enemyIntent(i, true),
                   combat_.playerPhase && tick_damage >= enemy.hp);
    }
    assignBoxed(hud.name,
                alive ? enemies_[i].name : enemies_[i].name + " · 已倒下", 167,
                21, 18);
    hud.name->setTextColor(Color4B(alive ? ui::Ink : ui::Muted));
    assignBoxed(hud.hp,
                std::to_string(enemy.hp) + "/" + std::to_string(enemy.maxHp),
                63, 18, 16);
    if (hud.poisonIcon) hud.poisonIcon->setVisible(alive && enemy.poison > 0);
    hud.status->setVisible(alive && enemy.poison > 0);
    assignBoxed(hud.status, std::to_string(enemy.poison), 25, 20, 16);
    assignBoxed(hud.extra_status, std::to_string(enemy.shield), 25, 20, 14);
    std::string ailments;
    if (enemy.weak > 0) ailments = "虚弱 " + std::to_string(enemy.weak);
    if (enemy.vulnerable > 0) {
      if (!ailments.empty()) ailments += " · ";
      ailments += "易伤 " + std::to_string(enemy.vulnerable);
    }
    assignBoxed(hud.ailments, ailments, 215, 20, 15);
    hud.ailments->setVisible(alive && !ailments.empty());
    hud.extra_status->setVisible(alive);
    if (hud.extra_icon) hud.extra_icon->setVisible(alive);
    setHealth(hud, enemy.hp, enemy.maxHp);
  }

  logPanel_->setVisible(logOpen_);
  assign(logButtonLabel_, logOpen_ ? "收起" : "展开");
  for (std::size_t i = 0; i < logLabels_.size(); ++i) {
    logLabels_[i]->setVisible(i < log_.size());
    if (i < log_.size()) assign(logLabels_[i], log_[i]);
  }

  hintPanel_->setVisible(hasSelection || !message_.empty());
  if (hasSelection) {
    const auto item = combat_.hand[static_cast<std::size_t>(selected_)];
    const auto card = item.card;
    const auto data = cardInfo(card);
    const auto theme = ui::cardTheme(data.kind);
    assignBoxed(hintTitle_, expansion::displayName(item.instance()), 292, 22, 20);
    hintTitle_->setTextColor(Color4B(theme.accent));
    std::string intent = enemyTarget ? "选择一名敌人" : "选择己方角色";
    if (card == Card::ShieldBash) {
      const int ratio = solo::shieldBashPercent(item.fortune) +
                        expansion::upgradeValues(item.instance()).shieldRatioBonus;
      const int damage = ContentCatalog::shieldBashDamage(
          combat_.shield, ratio, combat_.weak > 0,
          false, combat_.king);
      intent = "对无易伤目标 " + std::to_string(damage) + " 伤害，不耗盾";
    }
    if (card == Card::ArmorBreak) intent = "先造成伤害，再施加 2 回合易伤";
    if (card == Card::Catalyst && !preview_) intent = "对未中毒的敌人也可使用";
    if (card == Card::SmokeScreen)
      intent =
          preview_ ? "为自己加盾，让目标虚弱" : "点自己加盾，或点敌人指定虚弱";
    if (ContentCatalog::isLimitedHeal(card))
      intent = "药剂与圣愈共用次数：每回合一次，每战两次";
    assignBoxed(hintDetail_, message_.empty() ? intent : message_, 292, 20, 15);
  } else {
    assignBoxed(hintTitle_, message_, 292, 22, 20);
    assign(hintDetail_, "");
    hintTitle_->setTextColor(Color4B(ui::Gold));
  }
  renderHand();
  turnButton_->setVisible(!locked_);
  turnBusy_->setVisible(locked_);
  assign(turn_busy_label_, hand_opening_ ? "正在展开手牌" : "动作结算中");
}

void BattleScene::renderHand() {
  cardBoxes_.clear();
  card_slots_.clear();
  const auto size = combat_.hand.size();
  const float count = static_cast<float>(size);
  const float spacing = handSpacing(count);
  const float base_scale = handBaseScale(count);
  const float start = kHandCenter - (spacing * (count - 1) + kCardWidth) * 0.5f;
  for (std::size_t i = 0; i < handFaces_.size(); ++i) {
    auto& face = handFaces_[i];
    if (i >= size) {
      face.handIndex = -1;
      face.node->setVisible(false);
      continue;
    }
    const auto card = combat_.hand[i];
    const float column = static_cast<float>(i);
    const ui::Box box{start + spacing * column,
                      485.0f + 4.0f * std::abs(column - (count - 1) * 0.5f),
                      kCardWidth, kCardHeight};
    face.handIndex = static_cast<int>(i);
    const int shields =
        preview_ && card.card == Card::ShieldBash ? combat_.shield : -1;
    if (!(face.shown == card) || face.shownShield != shields) {
      face.illustration->removeAllChildren();
      ui::cardFace(face.illustration, {0, 0, kCardWidth, kCardHeight},
                   card.card, run_->hero(), false, true, card.fortune, shields,
                   !preview_, card.upgraded);
      face.shown = card;
      face.shownShield = shields;
    }
    if (!face.node->isVisible()) {
      face.node->setPosition(
          hand_opening_
              ? kOpeningStack
              : Vec2(box.x + box.w * 0.5f, ui::Height - box.y - box.h * 0.5f));
      face.node->setScale(base_scale * (hand_opening_ ? 0.86f : 1.0f));
      face.node->setRotation(hand_opening_ ? -18.0f : 0.0f);
      containHandCard(face.node);
      face.glow_amount = 0;
    }
    face.node->setVisible(true);
    face.dimmed->setVisible(!canPlayerPay(i) && !locked_);
    cardBoxes_.push_back(box);
    card_slots_.push_back(&face);
  }
}

void BattleScene::updateHand(float dt) {
  card_time_ += dt;
  if (hand_opening_) *hand_opening_ += dt;
  const float blend = 1.0f - std::exp(-19.0f * dt);
  const float count = static_cast<float>(combat_.hand.size());
  const float center = (count - 1.0f) * 0.5f;
  const float base_scale = handBaseScale(count);
  for (std::size_t i = 0; i < card_slots_.size(); ++i) {
    auto& face = *card_slots_[i];
    auto* node = face.node;
    const auto& box = cardBoxes_[i];
    const bool selected = selected_ == face.handIndex;
    const bool hovered = !locked_ && !deckOpen_ && hovered_ == face.handIndex;
    const float rise = selected ? 30.0f : hovered ? 18.0f : 0.0f;
    const float scale = base_scale * (selected || hovered ? kHoverScale : 1.0f);
    const float fan =
        std::clamp(static_cast<float>(face.handIndex) - center, -3.0f, 3.0f);
    const float angle =
        selected ? 0.0f : fan / 3.0f * (hovered ? kMaxFanAngle : 3.6f);
    const Vec2 spot(box.x + box.w * 0.5f,
                    ui::Height - box.y - box.h * 0.5f + rise);
    float progress = 1.0f;
    if (hand_opening_) {
      const float stagger = static_cast<float>(face.handIndex) * kFanStagger;
      const float time =
          std::clamp((*hand_opening_ - stagger) / kFanDuration, 0.0f, 1.0f);
      progress = time * time * (3.0f - 2.0f * time);
      const float arc = std::sin(progress * 3.14159265f);
      node->setPosition(
          kOpeningStack.lerp(spot, progress) +
          Vec2(-fan * 7.0f * arc, (52.0f - std::abs(fan) * 6) * arc));
      node->setScale(base_scale * (0.86f + 0.14f * progress));
      node->setRotation(-18.0f + (angle + 18.0f) * progress + fan * 8.0f * arc);
    } else {
      node->setPosition(node->getPosition().lerp(spot, blend));
      node->setScale(node->getScale() + (scale - node->getScale()) * blend);
      node->setRotation(node->getRotation() +
                        (angle - node->getRotation()) * blend);
    }
    containHandCard(node);
    const int order = selected ? 4 : hovered ? 3 : 2;
    if (node->getLocalZOrder() != order) node->setLocalZOrder(order);

    if (!node->isVisible()) continue;
    const float target = selected ? 1.0f : hovered ? 0.73f : 0.0f;
    const float difference = target - face.glow_amount;
    face.glow_amount = std::abs(difference) < 0.01f
                           ? target
                           : face.glow_amount + difference * blend;
    face.glow->clear();
    if (progress < 0.25f) continue;
    const auto fortune = face.shown->fortune;
    const auto accent = ui::fortuneEdge(fortune);
    const bool ultimate = fortune == solo::Fortune::Legendary;
    const bool gold = fortune == solo::Fortune::Upper;
    const float wave = 0.5f + 0.5f * std::sin(card_time_ * 3.2f +
                                              static_cast<float>(i) * 0.8f);
    const float pulse = ultimate ? 0.40f + wave * 0.46f
                        : gold   ? 0.17f + wave * 0.22f
                        : fortune == solo::Fortune::Middle
                            ? 0.06f + wave * 0.14f
                            : 0.05f + wave * 0.06f;
    const Vec2 corners[] = {{-69, -100}, {69, -100}, {69, 100}, {-69, 100}};
    const auto color = [&](float alpha) {
      return Color4F(accent.r / 255.0f, accent.g / 255.0f, accent.b / 255.0f,
                     alpha);
    };
    const float sweep = std::fmod(card_time_ * (ultimate ? 180.0f : 117.0f) +
                                      static_cast<float>(i) * 29,
                                  345.0f) -
                        172.0f;
    for (std::size_t j = 0; j < std::size(corners); ++j) {
      const Vec2 from = corners[j];
      const Vec2 to = corners[(j + 1) % std::size(corners)];
      face.glow->drawSegment(from, to, 1.2f,
                             color(pulse + face.glow_amount * 0.38f));
      if (!gold && !ultimate) continue;
      face.glow->drawSegment(from, to, ultimate ? 3.6f : 2.4f,
                             color(pulse * 0.42f));
      const float a = from.x + from.y * 0.58f;
      const float b = to.x + to.y * 0.58f;
      const float start = std::clamp((sweep - 16.0f - a) / (b - a), 0.0f, 1.0f);
      const float end = std::clamp((sweep + 16.0f - a) / (b - a), 0.0f, 1.0f);
      if (std::abs(start - end) < 0.015f) continue;
      const auto glow = from.lerp(to, (start + end) * 0.5f);
      face.glow->drawSegment(from.lerp(to, start), from.lerp(to, end),
                             ultimate ? 4.2f : 2.8f, color(0.85f));
      face.glow->drawDot(glow, 2.4f, Color4F(1, 0.92f, 0.56f, 0.85f));
      face.glow->drawDot(glow * 0.90f + Vec2(1, 3.0f + wave * 6.0f), 1.0f,
                         color(wave * 0.69f));
    }
    if (ultimate) {
      for (int spark = 0; spark < 12; ++spark) {
        const float phase = std::fmod(card_time_ * 0.69f + spark * 0.37f, 1.0f);
        const float side = spark % 2 == 0 ? -1.0f : 1.0f;
        const Vec2 pos(side * (67.0f + phase * 9.0f), -102.0f + phase * 204.0f);
        const float opacity = std::sin(phase * 3.14159f) * 0.74f;
        face.glow->drawSegment(pos - Vec2(side * 2, 5), pos, 1.2f,
                               Color4F(1.0f, 0.39f, 0.13f, opacity));
      }
    }
  }
  if (hand_opening_) {
    const float last_card =
        std::max(0.0f, static_cast<float>(card_slots_.size()) - 1.0f);
    if (*hand_opening_ >= kFanDuration + last_card * kFanStagger) {
      hand_opening_.reset();
      locked_ = false;
      refresh();
    }
  }
}

void BattleScene::renderDeck(Node* root) {
  ui::shade(root, {0, 0, ui::Width, ui::Height}, Color4B(3, 5, 9, 210),
            Color4B(3, 5, 9, 245), -1);
  ui::panel(root, {82, 62, 1116, 594}, ui::Panel, ui::Bronze, 12);
  ui::text(root, "本局牌组", 116, 106, 38, ui::Gold);
  const auto types = run_->battleDeck();
  std::vector<expansion::CardInstance> deck(types.begin(), types.end());
  if (const auto slot = run_->upgradedDeckIndex()) deck[*slot].upgraded = true;
  ui::text(root,
           "共 " + std::to_string(deck.size()) +
               " 张  ·  显示基础费用和效果，抽到手时按品级调整",
           119, 153, 19, ui::Muted);
  auto kinds = deck;
  std::sort(kinds.begin(), kinds.end(), [](const auto& left, const auto& right) {
    if (left.card != right.card) return left.card < right.card;
    return left.upgraded < right.upgraded;
  });
  kinds.erase(std::unique(kinds.begin(), kinds.end()), kinds.end());
  for (std::size_t i = 0; i < kinds.size(); ++i) {
    const auto card = kinds[i];
    const float x = 113.0f + static_cast<float>(i % 5) * 206.0f;
    const float y = 163.0f + static_cast<float>(i / 5) * 202.0f;
    ui::cardFace(root, {x, y, 120, 174}, card.card, displayHero(), false, true,
                 solo::Fortune::Middle, -1, false, card.upgraded);
    ui::text(root,
             "× " + std::to_string(std::count(deck.begin(), deck.end(), card)),
             x + 143, y + 80, 20, ui::Gold, true);
  }
  ui::button(
      root, {886, 573, 252, 54}, "返回战斗", [this] { showDeck(); }, true);
}
void BattleScene::showRules() {
  if (locked_ || finished_ || deckOpen_ || preview_) return;
  closeRelicDescription();
  if (rules_) {
    rules_->removeFromParent();
    rules_ = nullptr;
    refresh();
    return;
  }
  selected_ = -1;
  motion_.clearAim();
  rules_ = layer(board_, 9);
  hud_->setVisible(false);
  ui::shade(rules_, {0, 0, 1280, 720}, Color4B(6, 8, 14, 235),
            Color4B(5, 7, 10, 253), -1);
  ui::panel(rules_, {107, 69, 1066, 580}, ui::Panel, ui::Bronze, 14);
  ui::boxedLabel(rules_, "战斗规则", {150, 96, 400, 42}, 34, ui::Gold);
  const auto group = [this](float x, float y, const char* title, const char* a,
                            const char* b, const char* c) {
    constexpr float kColumnWidth = 448;
    ui::boxedLabel(rules_, title, {x, y - 14, kColumnWidth, 28}, 24, ui::Gold);
    const std::array lines{a, b, c};
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const float top = y + 28 + static_cast<float>(i) * 28;
      ui::boxedLabel(rules_, lines[i], {x, top, kColumnWidth, 24}, 17, ui::Ink);
    }
  };
  group(150, 184, "攻防与状态", "易伤使承受伤害增加 50%，护盾照常抵挡。",
        "虚弱使物理攻击降低 25%。", "中毒和毒爆绕过敌盾。中毒每回合减 1 层。");
  group(680, 184, "卡牌品级", "抽牌时确定品级，左上角显示实际费用。",
        "以挥砍为例，稀有 5 / 史诗 6 / 传奇 8。",
        "基础 2 费牌：稀有 1.5 费，史诗 2 费，传奇 2.5 费。");
  group(150, 329, "护盾与治疗", "换回合时，骑士最多留 12 盾，毒师护盾清零。",
        "盾击按当前护盾造成 2–20 点伤害，护盾不消耗。",
        "回生药剂与应急圣愈合计每回合一次，每战两次。");
  group(680, 329, "难度与绝世牌", "简单、正常获胜后回满，困难、地狱保留伤势。",
        "所有难度都能使用治疗牌，每场最多抽到一张绝世牌。",
        "绝世牌消耗 3 点能量，打出前一直留在手里。");
  ui::boxedLabel(rules_, "嗜血汲取无视护盾，每张打出后从本场牌组移除。",
                 {150, 486, 710, 24}, 17, ui::Muted);
  ui::boxedLabel(rules_, "淬毒吊坠：每回合首次施加异常，加 2 盾。",
                 {150, 514, 710, 24}, 17, ui::Muted);
  ui::boxedLabel(
      rules_,
      "守护指环：回合结束时，打出至少 3 张牌或有敌人中毒、易伤，加 3 盾。",
      {150, 542, 710, 24}, 17, ui::Muted);
  const auto badge = ContentCatalog::relicInfo(Relic::StrengthBadge, combat_.difficulty);
  ui::boxedLabel(rules_, std::string(badge.name) + "：" + badge.effect,
                 {150, 570, 710, 24}, 17, ui::Muted);
  ui::boxedLabel(rules_,
                 "每回合回满能量，三场战斗的上限依次为 3、4、5 点。基础 1 "
                 "费牌始终消耗 1 点。",
                 {150, 598, 710, 24}, 17, ui::Ink);
  ui::button(
      rules_, {887, 557, 242, 52}, "返回战斗", [this] { showRules(); }, true,
      21);
}

}  // namespace deckbuilder
