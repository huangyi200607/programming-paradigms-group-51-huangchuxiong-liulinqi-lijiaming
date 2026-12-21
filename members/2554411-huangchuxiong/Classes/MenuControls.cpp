#include "MenuControls.h"
#include "2d/CCActionEase.h"
#include "2d/CCActionInterval.h"
#include "base/CCEventDispatcher.h"
#include "base/CCEventListenerMouse.h"
#include <new>
#include <utility>

namespace deckbuilder::ui {
namespace {
constexpr int HoverAction = 803;

Vec2 screen(float x, float y)
{
    return {x, Height - y};
}

Color4F ink(Color3B color, float opacity)
{
    return {color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, opacity};
}

void bevel(DrawNode* draw, Box box, float cut, Color4F fill, Color4F rim, float width = 0.8f)
{
    cut = std::min(cut, box.h * 0.38f);
    const float x = box.x;
    const float y = box.y;
    const float r = x + box.w;
    const float b = y + box.h;
    const Vec2 edge[] = {
        screen(x, y + cut), screen(x, b - cut), screen(x + cut, b), screen(r - cut, b),
        screen(r, b - cut), screen(r, y + cut), screen(r - cut, y), screen(x + cut, y)
    };
    draw->drawPolygon(edge, 8, fill, width, rim);
}

void diamond(DrawNode* draw, float x, float y, float size, Color4F color)
{
    const Vec2 shape[] = {screen(x, y - size), screen(x - size, y),
        screen(x, y + size), screen(x + size, y)};
    draw->drawSolidPoly(shape, 4, color);
}
} // namespace

ActionItem* ActionItem::attach(Node* parent, Box box, const std::string& title,
                               std::function<void()> action, const ControlLook& look)
{
    auto* item = new (std::nothrow) ActionItem;
    if (!item) return nullptr;
    if (!item->setup(parent, box, title, std::move(action), look)) {
        delete item;
        return nullptr;
    }
    item->autorelease();
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(Vec2::ZERO);
    parent->addChild(menu, 5);
    item->listenForHover();
    return item;
}

bool ActionItem::setup(Node* parent, Box box, const std::string& title,
                       std::function<void()> action, const ControlLook& look)
{
    if (!initWithCallback([action = std::move(action)](Ref*) { if (action) action(); })) return false;
    box_ = box;
    look_ = look;
    setEnabled(look.enabled);
    setContentSize(Size(box.w, box.h));
    setPosition(screen(box.x + box.w * 0.5f, box.y + box.h * 0.5f));

    visual_ = Node::create();
    parent->addChild(visual_, look.style == ControlStyle::Tile ? 4 : 2);
    chrome_ = DrawNode::create();
    visual_->addChild(chrome_);
    const bool alignLeft = look.icon || !look.detail.empty();
    if (look.icon) {
        const float size = look.detail.empty() ? 27.0f : std::min(40.0f, box.h * 0.46f);
        artwork(visual_, look.icon, {box.x + 17, box.y + (box.h - size) * 0.5f, size, size});
    }
    if (!title.empty()) {
        const float x = alignLeft ? box.x + (look.icon ? 74.0f : 19.0f) : box.x + box.w * 0.5f;
        const float y = box.y + (look.detail.empty() ? 0.50f : 0.35f) * box.h;
        title_ = text(visual_, title, x, y, look.titleSize, Ink, !alignLeft);
        if (!look.detail.empty()) detail_ = text(visual_, look.detail, x, box.y + box.h * 0.72f, 16, Muted);
    }
    refreshLook();
    return true;
}

bool ActionItem::visibleForInput() const
{
    for (auto* node = static_cast<const Node*>(this); node; node = node->getParent()) {
        if (!node->isVisible()) return false;
    }
    return true;
}

void ActionItem::listenForHover()
{
    if (!isEnabled()) return;
    auto* listener = EventListenerMouse::create();
    listener->onMouseMove = [this](EventMouse* event) {
        const Vec2 cursor = convertToNodeSpace(Vec2(event->getCursorX(), event->getCursorY()));
        const bool inside = visibleForInput() && Rect(0, 0, box_.w, box_.h).containsPoint(cursor);
        if (inside == hovered_) return;
        hovered_ = inside;
        refreshLook();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
}

void ActionItem::setKeyboardFocus(bool focused)
{
    if (keyboardFocus_ == focused) return;
    keyboardFocus_ = focused;
    refreshLook();
}

void ActionItem::selected()
{
    MenuItem::selected();
    refreshLook();
}

void ActionItem::unselected()
{
    MenuItem::unselected();
    refreshLook();
}

void ActionItem::refreshLook()
{
    const bool disabled = !isEnabled();
    const bool pressed = !disabled && isSelected();
    const bool highlighted = !disabled && (hovered_ || keyboardFocus_);
    const bool primary = look_.style == ControlStyle::Primary;
    const bool quiet = look_.style == ControlStyle::Quiet;
    const bool tile = look_.style == ControlStyle::Tile;
    const Color4F clear(0, 0, 0, 0);
    const auto accent = look_.accent;
    const auto rim = ink(accent, disabled ? 0.20f : highlighted || look_.selected ? 1.0f : 0.61f);
    chrome_->clear();

    if (tile) {
        if (look_.selected || highlighted || pressed) {
            bevel(chrome_, box_, 13, pressed ? ink(accent, 0.15f) : clear, rim, highlighted ? 1.8f : 1.25f);
        }
    } else {
        auto fill = Color4F(0.075f, 0.104f, 0.126f, 0.95f);
        if (quiet) fill = highlighted ? Color4F(0.13f, 0.15f, 0.18f, 0.92f) : clear;
        else if (primary) fill = pressed ? Color4F(0.24f, 0.14f, 0.08f, 1) :
            highlighted ? Color4F(0.43f, 0.27f, 0.139f, 0.98f) : Color4F(0.30f, 0.19f, 0.107f, 0.98f);
        else if (highlighted || look_.selected) fill = Color4F(0.15f, 0.19f, 0.203f, 0.98f);
        if (disabled && !quiet) fill = Color4F(0.045f, 0.057f, 0.073f, 0.87f);

        if (!quiet) {
            const Box shadow{box_.x + 2, box_.y + 4, box_.w, box_.h};
            bevel(chrome_, shadow, 10, Color4F(0.01f, 0.015f, 0.022f, 0.60f), clear);
        }
        bevel(chrome_, box_, quiet ? 7 : 11, fill, quiet && !highlighted ? clear : rim,
            highlighted ? 1.35f : 0.8f);
        if (!quiet && box_.w >= 128 && box_.h >= 38) {
            const Box inset{box_.x + 4, box_.y + 4, box_.w - 8, box_.h - 8};
            bevel(chrome_, inset, 8, clear, ink(accent, disabled ? 0.10f : 0.25f), 0.44f);
        }
        if ((look_.icon || detail_) && box_.w >= 210 && !disabled) {
            const float x = box_.x + box_.w - 22;
            const float y = box_.y + box_.h * 0.5f;
            chrome_->drawSegment(screen(x - 6, y - 5), screen(x, y), 0.92f, rim);
            chrome_->drawSegment(screen(x, y), screen(x - 6, y + 5), 0.92f, rim);
        }
        if (highlighted && !quiet && box_.h >= 42) {
            diamond(chrome_, box_.x + 5, box_.y + box_.h * 0.5f, 3, rim);
        }
    }

    if (title_) title_->setTextColor(Color4B(disabled ? Color3B(132, 137, 141) :
        primary || highlighted || look_.selected ? Color3B(255, 232, 183) : Ink));
    if (detail_) detail_->setTextColor(Color4B(disabled ? Color3B(116, 120, 125) :
        primary ? Color3B(242, 209, 161) : Muted));
    if (!tile) {
        visual_->stopActionByTag(HoverAction);
        const float shift = pressed ? -2.0f : highlighted ? 1.3f : 0.0f;
        if (!visual_->isRunning()) visual_->setPositionY(shift);
        else if (std::abs(visual_->getPositionY() - shift) > 0.05f) {
            auto* move = EaseOut::create(MoveTo::create(0.085f, Vec2(0, shift)), 2);
            move->setTag(HoverAction);
            visual_->runAction(move);
        }
    }
}

void button(Node* parent, Box box, const std::string& title, const std::function<void()>& action,
            bool primary, float size)
{
    ControlLook look;
    look.style = primary ? ControlStyle::Primary : ControlStyle::Secondary;
    look.titleSize = size;
    ActionItem::attach(parent, box, title, action, look);
}

void plate(Node* parent, Box box, Color4F fill, Color4F outline, float cut)
{
    auto* draw = DrawNode::create();
    bevel(draw, box, cut, fill, outline);
    parent->addChild(draw);
}

void ornament(Node* parent, float x1, float x2, float y, Color4F color)
{
    auto* draw = DrawNode::create();
    const float mid = (x1 + x2) * 0.5f;
    draw->drawSegment(screen(x1, y), screen(mid - 10, y), 0.55f, color);
    draw->drawSegment(screen(mid + 10, y), screen(x2, y), 0.55f, color);
    diamond(draw, mid, y, 4.5f, color);
    parent->addChild(draw);
}

void crest(Node* parent, float x, float y, float scale)
{
    const auto p = [&](float dx, float dy) { return screen(x + dx * scale, y + dy * scale); };
    auto* draw = DrawNode::create();
    const Color4F copper(0.78f, 0.54f, 0.28f, 1);
    const Color4F light(0.97f, 0.81f, 0.53f, 1);
    const Vec2 perimeter[] = {p(0, -28), p(-22, 0), p(0, 28), p(22, 0)};
    draw->drawPolygon(perimeter, 4, Color4F(0.058f, 0.075f, 0.089f, 0.93f), scale, copper);
    draw->drawSegment(p(0, -16), p(0, 13), scale * 1.6f, light);
    draw->drawSegment(p(-10, 8), p(0, -13), scale * 0.86f, light);
    draw->drawSegment(p(0, -13), p(10, 8), scale * 0.86f, light);
    draw->drawSegment(p(-9, 8), p(9, 8), scale * 0.72f, copper);
    diamond(draw, x, y + 20 * scale, 2 * scale, light);
    parent->addChild(draw);
}
} // namespace deckbuilder::ui
