#include <algorithm>
#include <array>
#include <cmath>

#include "2d/CCActionInterval.h"
#include "AdventureArt.h"
#include "BattleMotion.h"
#include "CardView.h"
#include "MainMenuScene.h"
#include "MenuControls.h"
#include "base/CCDirector.h"

namespace deckbuilder {
using namespace cocos2d;

namespace {
const Color3B Ivory(246, 228, 194);
const Color3B Copper(229, 175, 105);
const Color3B Slate(167, 183, 194);
const Color4F Border(0.56f, 0.42f, 0.27f, 0.78f);
const Color4F SlateBorder(0.32f, 0.38f, 0.42f, 0.85f);
const Color4F Glass(0.043f, 0.068f, 0.085f, 0.94f);

void titleWordmark(Node* root) {
  Label* name = nullptr;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  if (const auto* windows = std::getenv("WINDIR")) {
    const std::string path = std::string(windows) + "/Fonts/STZHONGS.TTF";
    if (FileUtils::getInstance()->isFileExist(path))
      name = Label::createWithTTF("尖塔契约", path, 90.0f);
  }
#endif
  if (!name) name = ui::makeLabel("尖塔契约", 88.0f);

  name->setAnchorPoint(Vec2(0, 0.5f));
  name->setPosition(83, ui::Height - 183);
  name->setTextColor(Color4B(250, 229, 188, 255));
  name->setAdditionalKerning(4.0f);
  name->enableShadow(Color4B(0, 0, 0, 220), Size(2, -4));
  root->addChild(name, 1);
}

constexpr float kTau = 6.28318530718f;

void softLight(DrawNode* draw, const Vec2& center, float radius,
               const Color4F& color) {
  for (int i = 0; i < 11; ++i) {
    const float ratio = static_cast<float>(i) / 11.0f;
    draw->drawDot(
        center, radius * (1.0f - 0.91f * ratio),
        {color.r, color.g, color.b, color.a * (0.03f + 0.15f * ratio)});
  }
}

void drawBrazier(DrawNode* draw, float time) {
  // Anchor to the painted fire bowl in the 1280-by-720 title backdrop.
  const Vec2 bowl(1195, 247);
  const float flicker =
      0.85f + 0.12f * std::sin(time * 6.3f) + 0.07f * std::sin(time * 11.5f);
  softLight(draw, bowl + Vec2(3, 22), 82,
            {1.0f, 0.36f, 0.10f, 0.26f * flicker});
  softLight(draw, bowl + Vec2(24, 17), 129,
            {0.90f, 0.31f, 0.14f, 0.09f * flicker});

  for (int i = 0; i < 8; ++i) {
    const float tongue = static_cast<float>(i);
    const float phase = time * (6.1f + tongue * 0.43f) + tongue * 2.18f;
    const float height = (28.0f + std::sin(tongue * 0.79f) * 12.0f) *
                         (0.85f + 0.27f * std::sin(phase));
    const float foot = (tongue - 3.5f) * 6.6f;
    const auto point = [&](float progress, float side, float width) {
      const float bend =
          progress * (4.0f + 8.0f * std::sin(phase - progress * 4.6f));
      return bowl + Vec2(foot * (1.0f - 0.44f * progress) + bend + side * width,
                         progress * height);
    };
    for (int band = 0; band < 8; ++band) {
      const float a = static_cast<float>(band) / 8.0f;
      const float b = a + 0.125f;
      const float wide = (1.0f - a) * (3.0f + 5.0f * std::sin(a * 2.8f));
      const float narrow = (1.0f - b) * (3.0f + 5.0f * std::sin(b * 2.8f));
      const Vec2 outer[] = {point(a, -1, wide), point(a, 1, wide),
                            point(b, 1, narrow), point(b, -1, narrow)};
      draw->drawSolidPoly(
          outer, 4,
          {1.0f, 0.22f + 0.46f * (1.0f - a), 0.08f, 0.32f * (1.0f - a)});
      if (band < 6) {
        const Vec2 core[] = {point(a, -0.48f, wide), point(a, 0.48f, wide),
                             point(b, 0.48f, narrow), point(b, -0.48f, narrow)};
        draw->drawSolidPoly(core, 4, {1.0f, 0.85f, 0.45f, 0.32f * (1.0f - a)});
      }
    }
  }

  for (int i = 0; i < 28; ++i) {
    const float index = static_cast<float>(i);
    const float p =
        std::fmod(time * (0.22f + 0.017f * (i % 4)) + index * 0.341f, 1.0f);
    const Vec2 spark =
        bowl + Vec2(std::sin(p * 5.8f + index * 1.94f) * (9.0f + p * 23) -
                        p * 32 + (i % 7 - 3) * 5.0f,
                    8.0f + p * (84.0f + (i % 5) * 9.0f));
    const float alpha = std::sin(p * kTau * 0.5f) * (1.0f - 0.45f * p);
    draw->drawSegment(spark - Vec2(1.0f, 2.8f), spark, 0.55f + (i % 3) * 0.20f,
                      {1.0f, 0.59f, 0.24f, alpha});
  }
  for (int i = 0; i < 8; ++i) {
    const float x = 1143.0f + i * 6.8f + 3.5f * std::sin(time * 2.3f + i);
    const float y = 58.0f + i * 6.8f;
    draw->drawSegment(Vec2(x - 13.0f, y), Vec2(x + 12.0f, y), 0.65f,
                      {1.0f, 0.42f, 0.15f, 0.09f * flicker});
  }
}

void drawAstrolabe(DrawNode* draw, float time) {
  const Vec2 center(592.5f, 335.0f);
  const float glint = 0.58f + 0.19f * std::sin(time * 1.6f);
  softLight(draw, center, 35.0f, {1.0f, 0.71f, 0.33f, 0.36f * glint});
  draw->drawDot(center, 2.4f, {0.99f, 0.79f, 0.42f, glint});

  // Project three moving axial rings inside the stationary bronze frame.
  constexpr int kSegments = 48;
  for (int ring = 0; ring < 3; ++ring) {
    const float index = static_cast<float>(ring);
    const float phase = time * (0.55f + 0.14f * index) + index * 2.18f;
    const float tilt = std::sin(phase);
    const float depth = std::cos(phase);
    const float turn = 0.76f + index * 1.05f + 0.22f * std::sin(time * 0.4f);
    const Vec2 along(std::cos(turn), std::sin(turn));
    const Vec2 across(-along.y, along.x);
    const float radius = 56.0f - index * 10.0f;
    const auto point = [&](float angle) {
      const float axis = std::sin(angle);
      const float perspective = 1.0f + axis * depth * 0.18f;
      return center + (along * std::cos(angle) + across * (tilt * axis)) *
                          (radius * perspective);
    };
    for (int segment = 0; segment < kSegments; ++segment) {
      const float a = kTau * static_cast<float>(segment) / kSegments;
      const float b = a + kTau / kSegments;
      const float front_light = 0.50f + 0.50f * depth * std::sin(a);
      const float shine = std::max(0.0f, std::cos(a - phase * 1.5f));
      draw->drawSegment(point(a), point(b), 0.75f,
                        {1.0f, 0.67f, 0.28f, 0.09f + front_light * 0.23f});
      if (shine > 0.88f)
        draw->drawSegment(point(a), point(b), 1.22f,
                          {1.0f, 0.88f, 0.54f, (shine - 0.88f) * 4.0f});
    }
    const Vec2 mote = point(time * (0.92f + index * 0.13f) + index * 1.6f);
    draw->drawDot(mote, 4.4f, {1.0f, 0.67f, 0.27f, 0.18f});
    draw->drawDot(mote, 1.8f, {1.0f, 0.89f, 0.57f, 0.90f});
  }
}

void animateObservatory(Node* parent) {
  auto* light = DrawNode::create();
  light->setBlendFunc(BlendFunc::ADDITIVE);
  parent->addChild(light, -1);
  light->schedule(
      [light, elapsed = 0.0f](float dt) mutable {
        elapsed += std::min(dt, 0.060f);
        light->clear();
        const float drift = std::sin(elapsed * 0.29f);
        const Vec2 opening(823.0f + drift * 5.0f, 449.0f);
        softLight(light, opening, 78.0f, {0.91f, 0.88f, 0.77f, 0.12f});
        for (int beam = 0; beam < 4; ++beam) {
          const float x = 684.0f + beam * 25.0f + drift * 14.0f;
          light->drawTriangle(opening, Vec2(x, 211.0f + beam * 18.0f),
                              Vec2(x + 54.0f, 225.0f + beam * 19.0f),
                              {0.91f, 0.87f, 0.79f, 0.022f + 0.006f * drift});
        }
        drawAstrolabe(light, elapsed);
        drawBrazier(light, elapsed);
      },
      0.0f, "observatory-light");
}

void pageHeading(Node* root, const char* title, const char* detail) {
  ui::text(root, title, 65, 59, 43, Ivory);
  ui::text(root, detail, 67, 105, 17, Slate);
  ui::ornament(root, 65, 1215, 134, Border);
}

void footer(Node* root, const char* keys) {
  ui::ornament(root, 65, 1215, 601, Border);
  ui::text(root, keys, 640, 660, 16, Slate, true);
}

struct Rule {
  const char* name;
  const char* text;
  const char* icon;
};
}  // namespace

void MainMenuScene::menu(Node* root) {
  ui::shade(root, {0, 572, ui::Width, 148}, Color4B(8, 11, 14, 0),
            Color4B(8, 11, 14, 202), -2);
  animateObservatory(root);
  ui::crest(root, 110, 83, 1.08f);
  ui::line(root, 146, 83, 255, 83, Border, 0.70f);
  titleWordmark(root);
  ui::text(root, "卡组构筑冒险", 92, 244, 22, Slate);
  ui::ornament(root, 92, 440, 275, Border);

  float y = 304;
  if (hasRun()) {
    const std::string progress = std::string(run_->heroName()) + " · 已完成 " +
                                 std::to_string(run_->wins()) + " / 3 战";
    control(
        root, {92, y, 398, 78}, "继续本局", [this] { navigate(Page::Map); },
        {ui::ControlStyle::Primary, Copper, art::Turn, progress, false, true,
         29},
        true);
    y += 90;
  }
  control(
      root, {92, y, 398, 78}, "开始冒险",
      [this] { navigate(hasRun() ? Page::Restart : Page::Heroes); },
      {hasRun() ? ui::ControlStyle::Secondary : ui::ControlStyle::Primary,
       Copper, art::Attack, "第 1 章 · 灰影回廊", false, true, 29},
      !hasRun());
  y += 91;
  control(
      root, {92, y, 398, 57}, "卡牌图鉴",
      [this] {
        codexFilter_ = 0;
        showRules_ = false;
        navigate(Page::Rules);
      },
      {ui::ControlStyle::Secondary, Copper, art::Defend, "", false, true, 23});
  y += 67;
  control(root, {92, y, 398, 57}, "双人大厅",
          [this] {
            previewReady_ = false;
            navigate(Page::Lobby);
          },
          {ui::ControlStyle::Secondary, Copper, art::Shield, "本地演示", false,
           true, 21});

  control(root, {83, 648, 136, 47}, "退出游戏",
          [this] { navigate(Page::Quit); },
          {ui::ControlStyle::Quiet, Copper, nullptr, "", false, true, 18});
  ui::text(root, "方向键选择   ·   Enter 确认", 1178, 674, 17, Slate, true)
      ->setAnchorPoint(Vec2(1.0f, 0.5f));
}

void MainMenuScene::heroes(Node* root) {
  ui::shade(root, {0, 423, ui::Width, 297}, Color4B(4, 9, 13, 0),
            Color4B(4, 9, 13, 245), -2);
  pageHeading(root, "选择契约者", "选好角色和难度，就可以出发。");
  const auto addHero = [this, root](Hero hero, float y, Color3B accent,
                                    const char* specialty) {
    const bool selected = hero_ == hero;
    const auto& info = ContentCatalog::hero(hero);
    const ui::Box box{65, y, 313, 115};
    ui::plate(root, box, selected ? Color4F(0.16f, 0.17f, 0.17f, 0.96f) : Glass,
              selected ? Color4F(accent) : SlateBorder, 13);
    ui::artwork(root, art::heroAvatar(hero), {77, y + 9, 96, 96});
    ui::text(root, info.name, 179, y + 36, 27, selected ? Ivory : ui::Ink);
    ui::text(root, specialty, 180, y + 69, 17, selected ? accent : Slate);
    if (selected) ui::text(root, "已选", 333, y + 92, 14, accent, true);
    control(root, box, "",
            [this, hero] {
              if (hero_ != hero) {
                hero_ = hero;
                navigate(Page::Heroes);
              }
            },
            {ui::ControlStyle::Tile, accent, nullptr, "", selected});
  };
  addHero(Hero::Guard, 184, Copper, "护盾与近战");
  addHero(Hero::Alchemist, 315, ui::Jade, "叠毒、护盾与治疗");

  const auto& difficulty = ContentCatalog::difficulty(difficulty_);
  ui::plate(root, {65, 447, 313, 145}, Glass, Border, 12);
  ui::text(root, "单机难度", 80, 467, 18, Ivory);
  constexpr std::array<Difficulty, 4> levels{
      Difficulty::Novice, Difficulty::Standard, Difficulty::Nightmare,
      Difficulty::Hell};
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const auto level = levels[i];
    const bool selected = difficulty_ == level;
    control(root, {76.0f + 73.0f * static_cast<float>(i), 482, 67, 35},
            ContentCatalog::difficulty(level).name,
            [this, level] {
              difficulty_ = level;
              navigate(Page::DifficultyGuide);
            },
            {ui::ControlStyle::Secondary, selected ? ui::Jade : Copper, nullptr,
             "", selected, true, 16});
  }
  ui::text(root, difficulty.description, 80, 535, 14, Ivory);
  ui::text(root,
           "敌方生命与护盾 " + std::to_string(difficulty.enemyHpPercent) +
               "% · 敌方攻击 " + std::to_string(difficulty.enemyActionPercent) +
               "%",
           80, 554, 14, Slate);
  ui::text(root,
           "本角色生命 " +
               std::to_string(ContentCatalog::heroMaxHp(hero_, difficulty_)) +
               (difficulty.campHeal > 0
                    ? " · 营地回复 " + std::to_string(difficulty.campHeal)
                    : " · 营地仅可补牌"),
           80, 574, 14, Slate);

  const auto& info = ContentCatalog::hero(hero_);
  const auto accent = hero_ == Hero::Guard ? Copper : ui::Jade;
  ui::footing(root, 609, 564, 258, false);
  if (auto* portrait = ActorSprite::createActor(
          art::heroFull(hero_), {406, 153, 405, 414}, false,
          ActorSprite::ExpressionPaths{}, art::heroFace(hero_))) {
    root->addChild(portrait);
    portrait->schedule([portrait](float dt) { portrait->previewIdle(dt); },
                       0.0f, "hero-idle");
  }
  ui::ornament(root, 476, 742, 575, Color4F(accent));

  ui::plate(root, {838, 165, 377, 410}, Glass, Border, 14);
  ui::text(root, info.name, 862, 204, 32, accent);
  ui::artwork(root, art::Health, {863, 232, 29, 29});
  ui::text(
      root,
      std::to_string(ContentCatalog::heroMaxHp(hero_, difficulty_)) + " 生命",
      901, 246, 21);
  ui::artwork(root, art::Energy, {1025, 231, 26, 29});
  ui::text(root, "初始能量 3", 1060, 247, 21);
  ui::ornament(root, 861, 1190, 276, Border);
  ui::text(root, info.mechanism, 862, 303, 17, Ivory);
  const auto starter = ContentCatalog::equippedRelics(hero_, 0).front();
  const auto relic = ContentCatalog::relicInfo(starter, difficulty_);
  ui::artwork(root, art::relicIcon(starter), {861, 330, 42, 42});
  ui::boxedLabel(root, std::string("初始遗物 · ") + relic.name,
                 {913, 320, 274, 23}, 17, Copper);
  ui::boxedLabel(root, relic.effect, {913, 345, 274, 39}, 15, Ivory, false,
                 true);

  ui::text(root, "起始牌组", 862, 402, 22, Copper);
  std::vector<Card> types;
  for (Card card : info.startingDeck) {
    if (std::find(types.begin(), types.end(), card) == types.end())
      types.push_back(card);
  }
  for (std::size_t i = 0; i < types.size(); ++i) {
    const auto data = cardInfo(types[i]);
    const auto theme = ui::cardTheme(data.kind);
    const float x = 862.0f + static_cast<float>(i % 2) * 164.0f;
    const float y = 431.0f + static_cast<float>(i / 2) * 49.0f;
    ui::plate(root, {x, y, 153, 39}, Color4F(0.08f, 0.11f, 0.14f, 1),
              SlateBorder, 7);
    ui::artwork(root, theme.symbol, {x + 9, y + 8, 22, 22});
    ui::text(root, data.name, x + 39, y + 19, 17, theme.accent);
    ui::text(
        root,
        "×" + std::to_string(std::count(info.startingDeck.begin(),
                                        info.startingDeck.end(), types[i])),
        x + 130, y + 20, 16, Ivory, true);
  }

  footer(root, "方向键选择   ·   Enter 确认");
  control(root, {65, 630, 169, 56}, "返回", [this] { navigate(Page::Menu); },
          {ui::ControlStyle::Secondary, Copper});
  control(
      root, {971, 624, 244, 65}, "签署契约", [this] { beginRun(); },
      {ui::ControlStyle::Primary, Copper, art::Attack, "进入灰影回廊", false,
       true, 25},
      true);
}

void MainMenuScene::rules(Node* root) {
  pageHeading(root, "冒险图鉴", "查看卡牌与战斗规则。");
  const Hero catalogHero =
      page_ == Page::Rules && codexAlchemist_ ? Hero::Alchemist : Hero::Guard;
  const auto& cards = ContentCatalog::heroCards(catalogHero);
  constexpr const char* labels[] = {"全部卡牌", "攻击", "防御",
                                    "毒术",     "战术", "战斗规则"};
  constexpr float x0 = 63;
  for (int i = 0; i < 6; ++i) {
    const bool selected = showRules_ ? i == 5 : codexFilter_ == i;
    control(
        root, {x0, 163.0f + i * 69.0f, 216, 53}, labels[i],
        [this, i] {
          showRules_ = i == 5;
          if (!showRules_) {
            codexFilter_ = i;
            if (i == 3) codexAlchemist_ = true;
          }
          navigate(Page::Rules);
        },
        {ui::ControlStyle::Secondary, Copper, nullptr, "", selected}, selected);
  }
  control(root, {x0, 565, 216, 46},
          catalogHero == Hero::Guard ? "查看绝命毒师牌组" : "查看守护骑士牌组",
          [this] {
            codexAlchemist_ = !codexAlchemist_;
            showRules_ = false;
            codexFilter_ = 0;
            navigate(Page::Rules);
          },
          {ui::ControlStyle::Secondary, Copper, nullptr, "", false, true, 17});
  control(root, {x0, 626, 216, 51}, "返回主菜单",
          [this] { navigate(Page::Menu); },
          {ui::ControlStyle::Secondary, Copper});
  ui::plate(root, {303, 158, 912, 524}, Glass, Border, 14);

  if (showRules_) {
    const Rule help[] = {
        {"能量", "每回合回满。每赢一战，上限加 1，从 3 点升到 5 点。",
         art::Energy},
        {"目标", "选中卡牌后，点击敌人或己方角色完成出牌。", art::Attack},
        {"中毒", "中毒和毒爆绕过敌盾。中毒每回合减 1 层。", art::Poison},
        {"护盾", "换回合时，骑士最多留 12 盾，毒师护盾清零。", art::Defend},
        {"异常", "易伤使承受伤害 +50%，虚弱使物理攻击 −25%。", art::Health},
    };
    for (std::size_t i = 0; i < std::size(help); ++i) {
      const float y = 204.0f + i * 88.0f;
      ui::artwork(root, help[i].icon, {348, y - 19, 40, 40});
      ui::text(root, help[i].name, 412, y, 24, Copper);
      ui::text(root, help[i].text, 548, y + 2, 20, Ivory);
      if (i + 1 < std::size(help))
        ui::line(root, 348, y + 45, 1165, y + 45, Border, 0.5f);
    }
    return;
  }

  std::vector<Card> visible;
  const auto filter = static_cast<CardKind>(codexFilter_ - 1);
  for (Card card : cards) {
    if (codexFilter_ == 0 || cardInfo(card).kind == filter)
      visible.push_back(card);
  }
  const bool grid = visible.size() > 4;
  if (visible.empty())
    ui::text(root, "这套牌组没有此类牌。", 759, 409, 20, Slate, true);
  else
    ui::text(
        root,
        "图鉴按史诗预览。基础 2 费牌抽到稀有时消耗 1.5 点，传奇消耗 2.5 点。",
        759, 670, 15, Slate, true);
  const std::size_t columns = visible.size() > 10 ? 6 : 5;
  const float w = columns == 6 ? 122.0f : (grid ? 130.0f : 184.0f);
  const float h = grid ? 213.0f : 279.0f;
  const float gap = columns == 6 ? 145.0f : (grid ? 165.0f : 209.0f);
  for (std::size_t i = 0; i < visible.size(); ++i) {
    const std::size_t row = i / columns;
    const auto count = std::min(columns, visible.size() - row * columns);
    const float first =
        759.0f - (w + gap * static_cast<float>(count - 1)) * 0.5f;
    const float x = first + static_cast<float>(i % columns) * gap;
    const float y = grid ? 186.0f + static_cast<float>(row) * 239.0f : 256.0f;
    const auto card = visible[i];
    ui::cardFace(root, {x, y, w, h}, card, catalogHero, false, true,
                 solo::Fortune::Middle, -1, true);
  }
}

void MainMenuScene::difficultyGuide(Node* root) {
  const auto& info = ContentCatalog::difficulty(difficulty_);
  const std::size_t index = static_cast<std::size_t>(difficulty_);
  constexpr std::array<std::array<const char*, 4>, 4> dialogue{
      {{{"头一回进塔？慢慢来，我在这儿。", "赢了这一场，伤口就会愈合。",
         "不妨多试几种打法，看看哪套牌最顺手。",
         "要是抽到绝世牌，就留足能量试试它的威力。"}},
       {{"那家伙要是抡起了锤子，就先把盾举起来。",
         "撑到打赢，伤口就能愈合。中途可得靠你自己。",
         "打之前先看敌人打算做什么，别急着把牌全打光。",
         "运气好的话，你会碰上一张绝世牌。"}},
       {{"上一场落下的伤，会跟着你走进下一场。",
         "包里有治疗牌就留着，撑不住了再去营地歇脚。",
         "好牌没那么常见了，得算着手上的牌打。",
         "绝世牌更难遇到，手里的每一张牌都得用好。"}},
       {{"进了塔底，身上的伤就不会自己好了。",
         "营地只能补牌，想把血线拉回来，就靠治疗牌和吸血牌。",
         "这里很难遇到绝世牌。真抽到了，就挑准时机再用。",
         "别急，我先替你探探路，找到胜算再开门。"}}}};
  const std::array<Color3B, 4> accents{Color3B(155, 216, 183), Copper,
                                       Color3B(197, 171, 247),
                                       Color3B(249, 143, 113)};
  const auto accent = accents[index];
  ui::plate(root, {132, 78, 1016, 566}, Glass, Color4F(accent), 17);
  ui::shade(root, {145, 90, 371, 541},
            Color4B(accent.r, accent.g, accent.b, 54), Color4B(4, 7, 15, 192),
            -1);
  ui::ornament(root, 539, 1098, 228, Color4F(accent));
  auto* speaker = Node::create();
  root->addChild(speaker);
  auto* sprite =
      FileUtils::getInstance()->isFileExist(art::GuideNarrator)
          ? ui::artwork(speaker, art::GuideNarrator, {156, 119, 369, 478})
          : nullptr;
  if (!sprite) {
    speaker->setPosition(340, ui::Height - 366);
    auto* robe = DrawNode::create();
    speaker->addChild(robe);
    const Vec2 cloak[] = {{-148, -177}, {-117, 31}, {-54, 99},
                          {63, 99},     {125, 13},  {144, -177}};
    robe->drawPolygon(cloak, 6, Color4F(0.083f, 0.112f, 0.196f, 1), 2.5f,
                      Color4F(accent));
    const Vec2 hood[] = {{-60, 77}, {-49, 137}, {-13, 169},
                         {32, 162}, {67, 120},  {54, 74}};
    robe->drawPolygon(hood, 6, Color4F(0.16f, 0.19f, 0.29f, 1), 1.8f,
                      Color4F(accent));
    robe->drawDot(Vec2(5, 111), 31, Color4F(0.67f, 0.48f, 0.36f, 1));
    robe->drawDot(Vec2(-6, 116), 2.1f, Color4F(0.12f, 0.08f, 0.08f, 1));
    robe->drawDot(Vec2(15, 117), 2.1f, Color4F(0.12f, 0.08f, 0.08f, 1));
    robe->drawSegment(Vec2(-3, 103), Vec2(12, 104), 1.5f,
                      Color4F(0.31f, 0.18f, 0.15f, 1));
    auto* hand = DrawNode::create();
    hand->setPosition(-75, 30);
    speaker->addChild(hand);
    hand->drawSegment(Vec2(0, -49), Vec2(-50, 29), 15,
                      Color4F(0.19f, 0.23f, 0.34f, 1));
    hand->drawDot(Vec2(-54, 32), 13, Color4F(0.69f, 0.52f, 0.41f, 1));
    robe->drawDot(Vec2(70, -47), 33, Color4F(0.54f, 0.37f, 0.14f, 0.91f));
    robe->drawDot(Vec2(70, -47), 19, Color4F(accent));
    hand->runAction(RepeatForever::create(Sequence::create(
        RotateTo::create(0.80f, -12), RotateTo::create(1.1f, 10), nullptr)));
  }
  speaker->runAction(RepeatForever::create(
      Sequence::create(Spawn::create(MoveBy::create(1.7f, Vec2(0, 5)),
                                     ScaleTo::create(1.7f, 1.012f), nullptr),
                       Spawn::create(MoveBy::create(1.7f, Vec2(0, -5)),
                                     ScaleTo::create(1.7f, 1.0f), nullptr),
                       nullptr)));
  ui::text(root, "古塔守望者", 552, 136, 19, accent);
  ui::text(root,
           difficulty_ == Difficulty::Hell ? "地狱 · 生存模式" : info.name, 550,
           186, 37, Ivory);
  for (std::size_t i = 0; i < dialogue[index].size(); ++i)
    ui::text(root, dialogue[index][i], 552, 274 + static_cast<float>(i) * 47,
             20, Ivory);
  control(
      root, {550, 528, 235, 52}, "返回选择", [this] { navigate(Page::Heroes); },
      {ui::ControlStyle::Secondary, accent}, true);
  control(root, {811, 528, 269, 52}, "签署契约", [this] { beginRun(); },
          {ui::ControlStyle::Primary, accent});
}

void MainMenuScene::confirmation(Node* root) {
  const bool exiting = page_ == Page::Quit;
  ui::shade(root, {0, 0, ui::Width, ui::Height}, Color4B(2, 6, 9, 157),
            Color4B(2, 6, 9, 208), -1);
  ui::plate(root, {367, 195, 546, 326}, Glass, Border, 18);
  ui::crest(root, 640, 246, 0.69f);
  ui::text(root, exiting ? "退出游戏？" : "开始新的冒险？", 640, 316, 35, Ivory,
           true);
  if (!exiting || hasRun()) {
    ui::text(root,
             exiting ? "退出后会结束当前未完成的冒险。"
                     : "开始新冒险会结束当前这局。",
             640, 372, 18, Slate, true);
  }
  ui::ornament(root, 410, 870, 406, Border);
  control(
      root, {412, 434, 207, 55}, "取消", [this] { navigate(Page::Menu); },
      {ui::ControlStyle::Secondary, Copper}, true);
  control(root, {662, 434, 207, 55}, exiting ? "退出" : "开始新冒险",
          [this, exiting] {
            if (exiting)
              Director::getInstance()->end();
            else {
              run_.reset();
              navigate(Page::Heroes);
            }
          },
          {ui::ControlStyle::Primary, Copper});
}
}  // namespace deckbuilder
