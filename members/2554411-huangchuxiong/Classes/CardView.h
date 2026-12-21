#pragma once

#include "AdventureArt.h"
#include "BoardUi.h"
#include "SoloCombat.h"
#include "platform/CCFileUtils.h"

namespace deckbuilder::ui {
struct CardTheme {
  Color3B accent;
  Color4F ink;
  const char* type;
  const char* symbol;
};

inline CardTheme cardTheme(CardKind kind) {
  switch (kind) {
    case CardKind::Guard:
      return {{149, 208, 249}, {0.11f, 0.20f, 0.29f, 1}, "防御", art::Shield};
    case CardKind::Poison:
      return {{166, 230, 130}, {0.13f, 0.22f, 0.13f, 1}, "毒术", art::Poison};
    case CardKind::Tactic:
      return {{220, 182, 247}, {0.20f, 0.14f, 0.26f, 1}, "战术", art::Turn};
    case CardKind::Attack:
      return {{250, 184, 126}, {0.27f, 0.13f, 0.12f, 1}, "攻击", art::Attack};
  }
  return {Gold, Raised, "", nullptr};
}

inline Color3B fortuneEdge(solo::Fortune fortune) {
  switch (fortune) {
    case solo::Fortune::Upper:
      return {249, 205, 98};
    case solo::Fortune::Middle:
      return {207, 148, 93};
    case solo::Fortune::Lower:
      return {151, 187, 220};
    case solo::Fortune::Legendary:
      return {250, 138, 72};
  }
  return Gold;
}

// Use the native font for boxed text so Chinese glyphs don't depend on
// the current page of Cocos's shared TTF atlas.
inline constexpr float kBoxedRasterSize = 32.0f;

inline void fitBoxedLabel(Label* label, float width, float height, float size) {
  const auto measured = label->getContentSize();
  label->setScale(
      std::min({size / kBoxedRasterSize, width / std::max(1.0f, measured.width),
                height / std::max(1.0f, measured.height)}));
}

inline Label* boxedLabel(Node* parent, const std::string& value, Box box,
                         float size, Color3B color, bool centered = false,
                         bool wrap = false) {
  auto* label =
      Label::createWithSystemFont(value, "Microsoft YaHei", kBoxedRasterSize);
  label->setHorizontalAlignment(centered ? TextHAlignment::CENTER
                                         : TextHAlignment::LEFT);
  label->enableWrap(wrap);
  if (wrap) {
    label->setOverflow(Label::Overflow::RESIZE_HEIGHT);
    label->setDimensions(std::floor(box.w * kBoxedRasterSize / size), 0);
  }
  label->setTextColor(Color4B(color));
  label->setAnchorPoint(Vec2(centered ? 0.5f : 0.0f, 0.5f));
  label->setPosition(box.x + (centered ? box.w * 0.5f : 0.0f),
                     Height - box.y - box.h * 0.5f);
  fitBoxedLabel(label, box.w, box.h, size);
  parent->addChild(label, 1);
  return label;
}

inline void cardFace(Node* parent, Box box, Card card, Hero hero,
                     bool selected = false, bool affordable = true,
                     solo::Fortune fortune = solo::Fortune::Middle,
                     int shields = -1, bool showFortune = false) {
  const auto data = cardInfo(card);
  const auto theme = cardTheme(data.kind);
  const float scale = box.w / 140.0f;
  const auto x = [&](float offset) { return box.x + offset * scale; };
  const auto y = [&](float offset) { return box.y + offset * scale; };
  const float artHeight = box.h - 94 * scale;
  const bool ultimate = ContentCatalog::isUltimate(card);
  const auto grade = ultimate ? solo::Fortune::Legendary : fortune;
  const Color3B metal =
      showFortune || ultimate ? fortuneEdge(grade) : theme.accent;
  const auto edge = Color4F(metal);
  const Color4F dark = ultimate ? Color4F(0.18f, 0.041f, 0.046f, 1)
                                : Color4F(0.14f, 0.10f, 0.07f, 1);
  panel(parent, {box.x + 3 * scale, box.y + 5 * scale, box.w, box.h},
        Color4F(0.02f, 0.02f, 0.03f, 0.65f), Color4F::BLACK, 11 * scale);
  panel(parent, box, dark, edge, 9 * scale);
  panel(parent, {x(3), y(3), box.w - 6 * scale, box.h - 6 * scale},
        Color4F(0, 0, 0, 0), edge, 7 * scale);
  const char* primary = art::cardImage(card, hero);
  const char* fallback = art::cardFallback(card, hero);
  const auto* files = FileUtils::getInstance();
  auto illustration = artwork(
      parent,
      primary != fallback && !files->isFileExist(primary) ? fallback : primary,
      {x(6), y(6), box.w - 12 * scale, artHeight - 10 * scale}, true, 0, 0.31f);
  if (illustration && !affordable)
    illustration->setColor(Color3B(131, 139, 145));

  const float bandY = box.y + artHeight - 4 * scale;
  panel(parent,
        {x(5), bandY + 29 * scale, box.w - 10 * scale,
         box.y + box.h - bandY - 34 * scale},
        Color4F(0.73f, 0.62f, 0.45f, 1), edge, 5 * scale);
  panel(parent, {x(5), bandY, box.w - 10 * scale, 30 * scale},
        ultimate ? dark : theme.ink, edge, 5 * scale);
  boxedLabel(parent, data.name,
             {x(10), bandY + 3 * scale, 120 * scale, 23 * scale}, 19 * scale,
             affordable ? (ultimate ? metal : theme.accent) : Muted, true);
  artwork(parent, theme.symbol,
          {x(20), bandY + 35 * scale, 16 * scale, 16 * scale});
  const Color3B ink(49, 38, 28);
  boxedLabel(parent, theme.type,
             {x(42), bandY + 34 * scale, 43 * scale, 18 * scale}, 13 * scale,
             ink);
  if (showFortune || ultimate) {
    const auto fill =
        grade == solo::Fortune::Upper    ? Color4F(0.29f, 0.18f, 0.07f, 1)
        : grade == solo::Fortune::Middle ? Color4F(0.24f, 0.14f, 0.10f, 1)
        : ultimate                       ? dark
                                         : Color4F(0.13f, 0.22f, 0.29f, 1);
    panel(parent, {x(92), bandY + 33 * scale, 40 * scale, 20 * scale}, fill,
          edge, 4 * scale);
    boxedLabel(parent, solo::fortuneName(grade),
               {x(95), bandY + 34 * scale, 34 * scale, 17 * scale},
               13.5f * scale, metal, true);
  } else {
    line(parent, x(77), bandY + 44 * scale, x(119), bandY + 44 * scale,
         ui::Bronze, 0.6f);
  }
  const std::string rules =
      showFortune ? solo::cardText({card, grade})
      : card == Card::ShieldBash && shields >= 0
          ? std::to_string(ContentCatalog::shieldBashDamage(
                shields, solo::shieldBashPercent(grade))) +
                " 基础伤害\n不消耗护盾"
          : data.description;
  const float description_top = bandY + 55 * scale;
  boxedLabel(parent, rules,
             {x(10), description_top, 120 * scale,
              box.y + box.h - description_top - 8 * scale},
             14 * scale, ink, true, true);

  const Vec2 points[] = {{x(5), Height - y(5)},
                         {x(45), Height - y(5)},
                         {x(34), Height - y(39)},
                         {x(5), Height - y(39)}};
  auto jewel = DrawNode::create();
  jewel->drawPolygon(points, 4, dark, 1.4f * scale, edge);
  parent->addChild(jewel);
  const auto cost = solo::cardCost({card, grade});
  boxedLabel(parent, solo::energyText(cost),
             {x(7), y(10), 29 * scale, 24 * scale}, 20 * scale,
             affordable ? (selected ? Jade : metal) : Rose, true);
}
}  // namespace deckbuilder::ui
