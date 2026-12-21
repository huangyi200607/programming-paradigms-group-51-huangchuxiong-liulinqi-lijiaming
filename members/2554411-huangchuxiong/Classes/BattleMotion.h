#ifndef DECKBUILDER_CLASSES_BATTLE_MOTION_H_
#define DECKBUILDER_CLASSES_BATTLE_MOTION_H_

#include <array>
#include <string>
#include <vector>

#include "BoardUi.h"
#include "base/CCRefPtr.h"
#include "renderer/CCTexture2D.h"

namespace deckbuilder {
enum class Gesture {
  Strike,
  Heavy,
  Combo,
  Charge,
  Hammer,
  ShieldRush,
  Pounce,
  Cast,
  Guard,
  Hit,
  Fall
};
enum class Impact {
  Blade,
  Heavy,
  ShieldRush,
  Bottle,
  Catalyst,
  Poison,
  Burst,
  Hammer,
  Ward,
  Enemy
};

struct FaceBand {
  cocos2d::Vec2 center;
  cocos2d::Vec2 radius;
  cocos2d::Vec2 photo_radius;
};

struct FaceFrame {
  cocos2d::Vec2 eyes;
  cocos2d::Vec2 mouth;
};

struct FaceAtlas {
  const char* path;
  FaceBand eyes;
  FaceBand mouth;
  // Relative positions in a 627px tile, ordered attack, hurt, guard, defeat.
  std::array<FaceFrame, 4> frames;
};

class ActorSprite final : public cocos2d::Sprite {
 public:
  enum class Expression { Idle, Attack, Hurt, Guard, LowHp, Victory, Defeat };
  static constexpr std::size_t kExpressionCount = 7;
  using ExpressionPaths = std::array<std::string, kExpressionCount>;

  static ActorSprite* createActor(const char* path, ui::Box box, bool enemy,
                                  const ExpressionPaths& expressions,
                                  const FaceAtlas& face);
  void setExpression(Expression expression);
  Expression expression() const { return expression_; }
  void setLowHealth(bool low_health);
  static float contactTime(Gesture gesture);
  static constexpr float kComboFollowup = 0.13f;
  void frameFace(const cocos2d::Vec2& position, float width);
  void animate(Gesture gesture, float direction, float reach = 0.0f);
  void tick(float dt);
  void previewIdle(float dt);

 private:
  static constexpr int kColumns = 8;
  static constexpr int kRows = 12;
  void showExpression(Expression expression);
  void setFaceFrame(bool using_full_expression);
  void buildMesh();
  void pose(float lean, float squash, float arm, float chest_lift = 0.0f);
  void drawExpression(float progress, float windup);
  void drawWeapon(float windup, float follow_through);
  cocos2d::RefPtr<cocos2d::Texture2D> default_texture_;
  const FaceAtlas* face_ = nullptr;
  cocos2d::RefPtr<cocos2d::Texture2D> face_texture_;
  std::array<cocos2d::RefPtr<cocos2d::Texture2D>, kExpressionCount> textures_{};
  cocos2d::DrawNode* expression_glow_ = nullptr;
  cocos2d::DrawNode* weapon_ = nullptr;
  cocos2d::backend::UniformLocation flash_uniform_;
  cocos2d::backend::UniformLocation premultiplied_uniform_;
  cocos2d::backend::UniformLocation rim_uniform_;
  cocos2d::backend::UniformLocation texel_uniform_;
  ui::Box box_{};
  cocos2d::Vec2 home_;
  std::array<cocos2d::V3F_C4B_T2F, (kColumns + 1) * (kRows + 1)> vertices_{};
  std::array<unsigned short, kColumns * kRows * 6> indices_{};
  float phase_ = 0;
  float elapsed_ = 0;
  float duration_ = 0;
  float direction_ = 1;
  float reach_ = 0;
  float expression_hold_ = 0.0f;
  bool enemy_ = false;
  bool fallen_ = false;
  bool low_health_ = false;
  Expression expression_ = Expression::Idle;
  Gesture gesture_ = Gesture::Strike;
};

class BattleMotion {
 public:
  void init(cocos2d::Node* battlefield, cocos2d::Node* overlay, bool boss);
  void aim(const cocos2d::Vec2& from, const cocos2d::Vec2& to,
           cocos2d::Color3B color);
  void clearAim();
  void fire(Impact kind, const cocos2d::Vec2& start, const cocos2d::Vec2& end,
            float travel = 0.0f, float delay = 0.0f);
  void number(const std::string& value, const cocos2d::Vec2& at,
              cocos2d::Color3B color);
  void setPoisonedUnits(const std::vector<cocos2d::Vec2>& positions);
  void shake(float duration, float strength);
  void playerDamaged();
  void tick(float dt, float combat_dt);

 private:
  void updateAtmosphere();
  void updateScreenFeedback(float dt);
  void drawPoisonTrails();
  struct Effect {
    Impact kind;
    cocos2d::Vec2 start;
    cocos2d::Vec2 end;
    float travel;
    float elapsed = 0;
  };
  cocos2d::Node* layer_ = nullptr;
  cocos2d::Node* battlefield_ = nullptr;
  cocos2d::Vec2 battlefield_origin_;
  cocos2d::DrawNode* effects_ = nullptr;
  cocos2d::DrawNode* aim_ = nullptr;
  cocos2d::DrawNode* atmosphere_ = nullptr;
  cocos2d::Node* vignette_ = nullptr;
  std::vector<Effect> active_;
  std::vector<cocos2d::Vec2> poisoned_units_;
  float world_time_ = 0.0f;
  float shake_time_ = 0.0f;
  float shake_duration_ = 0.0f;
  float shake_strength_ = 0.0f;
  float vignette_time_ = 0.0f;
  bool boss_ = false;
  std::array<cocos2d::Label*, 8> numbers_{};
  std::size_t nextNumber_ = 0;
  float numberScale_ = 1;
};
}  // namespace deckbuilder

#endif  // DECKBUILDER_CLASSES_BATTLE_MOTION_H_
