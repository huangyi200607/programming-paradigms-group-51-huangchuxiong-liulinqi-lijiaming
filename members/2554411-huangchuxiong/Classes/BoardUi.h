#pragma once

#include "2d/CCDrawNode.h"
#include "2d/CCLabel.h"
#include "2d/CCLayer.h"
#include "2d/CCMenu.h"
#include "2d/CCMenuItem.h"
#include "2d/CCScene.h"
#include "2d/CCSprite.h"
#include "platform/CCFileUtils.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <functional>
#include <string>

namespace deckbuilder {
namespace ui {
using namespace cocos2d;

constexpr float Width = 1280;
constexpr float Height = 720;

struct Box { float x, y, w, h; };

inline const Color3B Ink(234, 239, 244);
inline const Color3B Muted(161, 180, 197);
inline const Color3B Gold(241, 195, 116);
inline const Color3B Jade(112, 224, 193);
inline const Color3B Rose(250, 158, 162);
inline const Color4F Panel(0.045f, 0.074f, 0.098f, 0.91f);
inline const Color4F Raised(0.09f, 0.132f, 0.157f, 0.99f);
inline const Color4F Active(0.126f, 0.23f, 0.222f, 0.98f);
inline const Color4F Edge(0.34f, 0.41f, 0.43f, 1);
inline const Color4F Bronze(0.65f, 0.49f, 0.30f, 1);

inline void panel(Node* parent, Box box, Color4F fill = Panel, Color4F edge = Edge, float radius = 16)
{
    radius = std::min(radius, std::min(box.w, box.h) * 0.5f);
    constexpr int segments = 7;
    constexpr float quarter = 1.57079632679f;
    const float bottom = Height - box.y - box.h;
    const Vec2 corners[] = {
        {box.x + box.w - radius, bottom + radius},
        {box.x + box.w - radius, bottom + box.h - radius},
        {box.x + radius, bottom + box.h - radius},
        {box.x + radius, bottom + radius}
    };
    std::array<Vec2, 4 * segments> points;
    for (int corner = 0; corner < 4; ++corner) {
        for (int step = 0; step < segments; ++step) {
            const float angle = (corner - 1 + static_cast<float>(step) / (segments - 1)) * quarter;
            points[corner * segments + step] = corners[corner] + Vec2(std::cos(angle), std::sin(angle)) * radius;
        }
    }
    auto draw = DrawNode::create();
    draw->drawSolidPoly(points.data(), static_cast<unsigned>(points.size()), fill);
    draw->drawPoly(points.data(), static_cast<unsigned>(points.size()), true, edge);
    parent->addChild(draw);
}


inline Label* makeLabel(const std::string& value, float size)
{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
    const float rasterSize = size <= 40.0f ? 32.0f : 64.0f;
    auto* label = Label::createWithSystemFont(value.empty() ? " " : value,
                                              "Microsoft YaHei", rasterSize);
    if (label) {
        label->setScale(size / rasterSize);
        return label;
    }
#endif
    return Label::createWithSystemFont(value, "Microsoft YaHei", size);
}

inline Label* text(Node* parent, const std::string& value, float x, float y, float size,
                   Color3B color = Ink, bool centered = false)
{
    auto label = makeLabel(value, size);
    label->setAnchorPoint(Vec2(centered ? 0.5f : 0, 0.5f));
    label->setTextColor(Color4B(color));
    if (size >= 24) label->enableShadow(Color4B(0, 0, 0, 205), Size(1, -1));
    label->setPosition(x, Height - y);
    parent->addChild(label, 1);
    return label;
}

inline Sprite* artwork(Node* parent, const char* path, Box box, bool cover = false,
                       int layer = 0, float cropY = 0.36f)
{
    if (!path) return nullptr;
    auto sprite = Sprite::create(path);
    if (!sprite) {
        CCLOG("DeckBuilder artwork missing: %s", path);
        return nullptr;
    }

    auto rect = sprite->getTextureRect();
    const float scaleX = box.w / rect.size.width;
    const float scaleY = box.h / rect.size.height;
    const float scale = cover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    if (cover) {
        const Size crop(box.w / scale, box.h / scale);
        rect.origin.x += (rect.size.width - crop.width) * 0.5f;
        rect.origin.y += (rect.size.height - crop.height) * cropY;
        rect.size = crop;
        sprite->setTextureRect(rect);
    }
    sprite->setScale(scale);
    sprite->setPosition(box.x + box.w * 0.5f, Height - box.y - box.h * 0.5f);
    parent->addChild(sprite, layer);
    return sprite;
}

inline void shade(Node* parent, Box box, Color4B top, Color4B bottom, int layer)
{
    auto gradient = LayerGradient::create(top, bottom, Vec2(0, -1));
    gradient->setPosition(box.x, Height - box.y - box.h);
    gradient->setContentSize(Size(box.w, box.h));
    parent->addChild(gradient, layer);
}

inline Node* board(Scene* scene, const char* background = nullptr, std::uint8_t dim = 32)
{
    auto root = Node::create();
    scene->addChild(root);
    auto base = LayerColor::create(Color4B(10, 17, 24, 255), Width, Height);
    root->addChild(base, -5);
    artwork(root, background, {0, 0, Width, Height}, true, -4);
    shade(root, {0, 0, Width, Height}, Color4B(6, 11, 18, dim), Color4B(6, 11, 18, dim), -3);
    return root;
}

inline void hitArea(Node* parent, Box box, const std::function<void()>& action)
{
    auto item = MenuItem::create([action](Ref*) { action(); });
    item->setContentSize(Size(box.w, box.h));
    item->setPosition(box.x + box.w / 2, Height - box.y - box.h / 2);
    auto menu = Menu::create(item, nullptr);
    menu->setPosition(Vec2::ZERO);
    parent->addChild(menu, 3);
}

void button(Node* parent, Box box, const std::string& title, const std::function<void()>& action,
            bool primary = false, float size = 23);

inline void line(Node* parent, float x1, float y1, float x2, float y2,
                 Color4F color = Edge, float radius = 1.5f)
{
    auto draw = DrawNode::create();
    draw->drawSegment(Vec2(x1, Height - y1), Vec2(x2, Height - y2), radius, color);
    parent->addChild(draw);
}

inline void footing(Node* parent, float x, float y, float width, bool highlighted)
{
    auto draw = DrawNode::create();
    draw->drawSolidCircle(Vec2(x, Height - y), width * 0.5f, 0.0f, 48, 1.0f, 0.15f,
        highlighted ? Color4F(0.36f, 0.86f, 0.73f, 0.52f) : Color4F(0.02f, 0.02f, 0.02f, 0.56f));
    parent->addChild(draw);
}

inline void meter(Node* parent, Box box, int value, int maximum, Color4F ink)
{
    panel(parent, box, Color4F(0.08f, 0.10f, 0.12f, 1), Edge, 5);
    if (value > 0 && maximum > 0) {
        const float amount = (box.w - 4) * std::clamp(static_cast<float>(value) / maximum, 0.0f, 1.0f);
        panel(parent, {box.x + 2, box.y + 2, amount, box.h - 4}, ink, ink, 4);
    }
}

inline void header(Node* parent, const std::string& title, const std::string& subtitle)
{
    text(parent, title, 58, 59, 37);
    text(parent, subtitle, 60, 109, 18, Muted);
    line(parent, 60, 135, 1220, 135);
}
} // namespace ui
} // namespace deckbuilder

