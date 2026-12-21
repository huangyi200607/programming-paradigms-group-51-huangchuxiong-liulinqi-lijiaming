#pragma once

#include "BoardUi.h"

namespace deckbuilder::ui {
enum class ControlStyle { Primary, Secondary, Quiet, Tile };

struct ControlLook {
    ControlStyle style = ControlStyle::Secondary;
    Color3B accent = Gold;
    const char* icon = nullptr;
    std::string detail;
    bool selected = false;
    bool enabled = true;
    float titleSize = 24;
};

class ActionItem final : public MenuItem {
public:
    static ActionItem* attach(Node* parent, Box box, const std::string& title,
                              std::function<void()> action, const ControlLook& look = {});

    void setKeyboardFocus(bool focused);
    void selected() override;
    void unselected() override;

private:
    bool setup(Node* parent, Box box, const std::string& title,
               std::function<void()> action, const ControlLook& look);
    void refreshLook();
    void listenForHover();
    bool visibleForInput() const;

    Box box_{};
    ControlLook look_;
    Node* visual_ = nullptr;
    DrawNode* chrome_ = nullptr;
    Label* title_ = nullptr;
    Label* detail_ = nullptr;
    bool keyboardFocus_ = false;
    bool hovered_ = false;
};

void plate(Node* parent, Box box, Color4F fill, Color4F outline, float bevel = 11);
void ornament(Node* parent, float x1, float x2, float y, Color4F color = Bronze);
void crest(Node* parent, float x, float y, float scale);
} // namespace deckbuilder::ui
