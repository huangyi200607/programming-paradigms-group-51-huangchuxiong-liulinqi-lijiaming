#include "BattleMotion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <new>

#include "2d/CCActionInstant.h"
#include "2d/CCActionInterval.h"
#include "base/CCDirector.h"
#include "platform/CCFileUtils.h"
#include "renderer/CCTextureCache.h"
#include "renderer/ccShaders.h"

namespace deckbuilder {
using cocos2d::BlendFunc;
using cocos2d::Color3B;
using cocos2d::Color4B;
using cocos2d::Color4F;
using cocos2d::DelayTime;
using cocos2d::Director;
using cocos2d::DrawNode;
using cocos2d::FadeOut;
using cocos2d::FileUtils;
using cocos2d::Hide;
using cocos2d::LayerGradient;
using cocos2d::MoveBy;
using cocos2d::Node;
using cocos2d::Rect;
using cocos2d::ScaleTo;
using cocos2d::Sequence;
using cocos2d::Size;
using cocos2d::Spawn;
using cocos2d::Vec2;
using cocos2d::Vec3;
using cocos2d::Vec4;

namespace {
constexpr float kPi = 3.14159265359f;
constexpr float kVignetteDuration = 0.33f;

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
// Preserve the PNG alpha and Cocos's premultiplied color path during a hit
// flash.
constexpr char kActorFragment[] = R"glsl(
varying vec4 v_fragmentColor;
varying vec2 v_texCoord;
uniform sampler2D u_texture;
uniform sampler2D u_faceAtlas;
uniform float u_hitFlash;
uniform float u_premultiplied;
uniform float u_lowHealth;
uniform vec2 u_texel;
uniform vec2 u_baseSize;
uniform vec4 u_eyeArea;
uniform vec4 u_mouthArea;
uniform vec4 u_photoPoints;
uniform vec4 u_photoScale;
uniform vec3 u_faceControl;

float faceWeight(vec2 local, vec2 radius) {
    if (radius.x <= 0.0 || any(greaterThanEqual(abs(local), radius))) return 0.0;
    vec2 ratio = local / radius;
    return 1.0 - smoothstep(0.40, 1.0, dot(ratio, ratio));
}

void main() {
    vec4 pixel = texture2D(u_texture, v_texCoord);
    vec3 white = vec3(mix(1.0, pixel.a, u_premultiplied));
    vec3 color = pixel.rgb;
    if (pixel.a > 0.0 && any(notEqual(u_faceControl, vec3(0.0)))) {
        vec2 xy = v_texCoord * u_baseSize;
        vec2 eye = xy - u_eyeArea.xy;
        vec2 mouth = xy - u_mouthArea.xy;
        float upper = faceWeight(eye, u_eyeArea.zw);
        float lower = faceWeight(mouth, u_mouthArea.zw);
        if (u_faceControl.x > 0.0) {
            if (upper > 0.0) {
                vec3 photo = texture2D(u_faceAtlas, u_photoPoints.xy + eye * u_photoScale.xy).rgb;
                color = mix(color, photo * white, upper * u_faceControl.x);
            }
            if (lower > 0.0) {
                vec3 photo = texture2D(u_faceAtlas, u_photoPoints.zw + mouth * u_photoScale.zw).rgb;
                color = mix(color, photo * white, lower * u_faceControl.x);
            }
        } else if (upper > 0.0 || lower > 0.0) {
            // Deform the original eyes and mouth locally when the atlas is absent.
            float eyeShift = upper * (eye.y * u_faceControl.y - 0.08 * eye.x);
            float lipShift = lower * (mouth.y * u_faceControl.z + 0.12 * mouth.x);
            vec2 shifted = v_texCoord + vec2(0.0, (eyeShift + lipShift) / u_baseSize.y);
            vec4 source = texture2D(u_texture, shifted);
            color = mix(color, source.rgb, min(1.0, upper + lower) * step(0.65, source.a));
        }
    }
    if (u_lowHealth > 0.0 && pixel.a > 0.0) {
        float neighbor = min(
            min(texture2D(u_texture, v_texCoord - vec2(u_texel.x, 0.0)).a,
                texture2D(u_texture, v_texCoord + vec2(u_texel.x, 0.0)).a),
            min(texture2D(u_texture, v_texCoord - vec2(0.0, u_texel.y)).a,
                texture2D(u_texture, v_texCoord + vec2(0.0, u_texel.y)).a));
        float rim = clamp((pixel.a - neighbor) * 2.0, 0.0, 1.0) * u_lowHealth;
        color = mix(color, vec3(0.65, 0.07, 0.15) * white, rim);
    }
    gl_FragColor = vec4(mix(color, white, u_hitFlash), pixel.a) * v_fragmentColor;
}
)glsl";
#endif

float smooth(float value) {
  const float t = std::clamp(value, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Color4F tint(Color3B color, float opacity) {
  return {color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, opacity};
}

Color3B effectColor(Impact kind) {
  switch (kind) {
    case Impact::Blade:
      return {255, 203, 126};
    case Impact::Heavy:
      return {255, 135, 72};
    case Impact::ShieldRush:
      return {116, 196, 255};
    case Impact::Bottle:
    case Impact::Poison:
      return {167, 241, 97};
    case Impact::Catalyst:
      return {113, 245, 155};
    case Impact::Burst:
      return {217, 255, 105};
    case Impact::Hammer:
      return {255, 151, 83};
    case Impact::Ward:
      return {120, 203, 255};
    case Impact::Enemy:
      return {250, 121, 158};
  }
  return Color3B::WHITE;
}

float impactTime(Impact kind) {
  if (kind == Impact::Hammer) return 0.76f;
  if (kind == Impact::Heavy || kind == Impact::Burst ||
      kind == Impact::ShieldRush)
    return 0.60f;
  if (kind == Impact::Ward || kind == Impact::Poison ||
      kind == Impact::Bottle || kind == Impact::Catalyst)
    return 0.54f;
  return 0.39f;
}

Vec2 arcPoint(const Vec2& from, const Vec2& to, float height, float progress) {
  return from.lerp(to, progress) +
         Vec2(0.0f, 4.0f * height * progress * (1.0f - progress));
}

void ring(DrawNode* draw, Vec2 center, float radius, float aspect, float width,
          Color4F color) {
  Vec2 previous = center + Vec2(radius, 0);
  for (int i = 1; i <= 26; ++i) {
    const float theta = 2.0f * kPi * static_cast<float>(i) / 26.0f;
    const Vec2 next = center + Vec2(std::cos(theta) * radius,
                                    std::sin(theta) * radius * aspect);
    draw->drawSegment(previous, next, width, color);
    previous = next;
  }
}

void drawBottle(DrawNode* draw, const Vec2& at, float angle) {
  const Vec2 up(std::sin(angle), std::cos(angle));
  const Vec2 side(up.y, -up.x);
  const auto spot = [&](float x, float y) { return at + side * x + up * y; };
  const Vec2 glass[] = {spot(-7, -11), spot(7, -11), spot(9, -5),  spot(7, 2),
                        spot(3, 6),    spot(3, 11),  spot(-3, 11), spot(-3, 6),
                        spot(-7, 2),   spot(-9, -5)};
  const Vec2 fill[] = {spot(-6, -8), spot(6, -8), spot(7, -3), spot(3, 0),
                       spot(-6, -3)};
  draw->drawDot(at, 18, tint(Color3B(80, 239, 111), 0.25f));
  draw->drawSolidPoly(fill, 5, tint(Color3B(143, 255, 125), 0.86f));
  for (std::size_t i = 0; i < std::size(glass); ++i) {
    draw->drawSegment(glass[i], glass[(i + 1) % std::size(glass)], 1.0f,
                      tint(Color3B(203, 255, 185), 0.95f));
  }
  draw->drawSegment(spot(-3, 12), spot(3, 12), 2.1f,
                    tint(Color3B(254, 190, 92), 0.94f));
}

void drawSlashArc(DrawNode* draw, const Vec2& at, float facing, float progress,
                  float radius, Color3B color) {
  const float fade = (1.0f - progress) * (1.0f - progress);
  for (int layer = 0; layer < 4; ++layer) {
    const float depth = static_cast<float>(layer);
    const float span = radius * (0.85f + progress * 0.5f - depth * 0.065f);
    const auto spot = [&](float t) {
      const float angle =
          -1.15f + (t + progress * 0.46f + depth * 0.047f) * 2.38f;
      return at + Vec2(facing * (std::cos(angle) - 0.62f) * span,
                       -std::sin(angle) * span * 0.75f);
    };
    for (int i = 1; i <= 16; ++i) {
      const float t = static_cast<float>(i) / 16.0f;
      const float profile = std::sin(t * kPi);
      const Color3B ink = layer == 0 ? Color3B(255, 246, 216) : color;
      draw->drawSegment(
          spot(t - 0.0625f), spot(t), (2.5f + depth * 1.7f) * profile + 0.4f,
          tint(ink, fade * profile * (layer == 0 ? 0.92f : 0.45f)));
    }
  }
}

void drawShards(DrawNode* draw, const Vec2& at, float progress, float scale,
                Color3B color) {
  for (int i = 0; i < 12; ++i) {
    const float angle = static_cast<float>(i) * 2.3999f;
    const Vec2 launch(std::cos(angle), std::abs(std::sin(angle)));
    const Vec2 spot = at +
                      launch * (scale * progress *
                                (0.6f + static_cast<float>(i % 5) * 0.09f)) -
                      Vec2(0, 63.0f * progress * progress);
    const Vec2 axis(std::cos(angle + progress * 8.0f),
                    std::sin(angle + progress * 8.0f));
    const Vec2 side(-axis.y, axis.x);
    const Vec2 triangle[] = {spot + axis * 7.0f,
                             spot - axis * 4.0f + side * 3.5f,
                             spot - axis * 3.0f - side * 3.5f};
    draw->drawSolidPoly(triangle, 3, tint(color, (1.0f - progress) * 0.8f));
  }
}

void slash(DrawNode* draw, Vec2 at, float direction, float progress,
           float scale, Color3B color) {
  const float opacity = (1.0f - progress) * (1.0f - progress);
  const float angle = direction * (0.28f + progress * 0.66f);
  const Vec2 axis(std::cos(angle), std::sin(angle));
  const Vec2 perpendicular(-axis.y, axis.x);
  const float size = scale * (0.7f + progress * 0.65f);
  const Vec2 low = at - axis * size;
  const Vec2 end = at + axis * size;
  const Vec2 wide[] = {
      low, at + perpendicular * (14 * opacity), end,
      at - perpendicular * (26 * opacity) + axis * (size * 0.23f)};
  const Vec2 core[] = {low, at + perpendicular * (4 * opacity), end,
                       at - perpendicular * (6 * opacity)};
  for (int i = 3; i > 0; --i) {
    const float depth = static_cast<float>(i);
    const Vec2 offset = perpendicular * (-depth * (10.0f + 14.0f * progress));
    const Vec2 trail[] = {low + offset, at + offset - axis * (depth * 12.0f),
                          end - axis * (depth * 12.0f),
                          at + offset * 1.4f + axis * (size * 0.35f)};
    draw->drawSolidPoly(trail, 4,
                        tint(color, opacity * (0.30f - depth * 0.06f)));
  }
  draw->drawSolidPoly(wide, 4, tint(color, opacity * 0.74f));
  draw->drawSolidPoly(core, 4, tint(Color3B(255, 246, 224), opacity));
  draw->drawSegment(at - axis * (size * 0.35f), end, 1.1f,
                    tint(Color3B::WHITE, opacity));
}

void sparks(DrawNode* draw, Vec2 at, float progress, float scale, Color3B color,
            int count) {
  for (int i = 0; i < count; ++i) {
    const float theta = static_cast<float>(i) * 2.39996f;
    const Vec2 ray(std::cos(theta), std::sin(theta));
    const float distance = scale * (0.50f + static_cast<float>(i % 5) * 0.14f);
    const Vec2 p = at + ray * (distance * (0.08f + progress)) +
                   Vec2(0, -65 * progress * progress);
    const float size = (2.6f + static_cast<float>(i % 3)) * (1.0f - progress);
    draw->drawSegment(p - ray * (8.0f * (1.0f - progress)), p, size * 0.60f,
                      tint(color, 0.87f * (1.0f - progress)));
    draw->drawDot(p, size * 0.43f,
                  tint(Color3B::WHITE, 0.76f * (1.0f - progress)));
  }
}
}  // namespace

ActorSprite* ActorSprite::createActor(const char* path, ui::Box box, bool enemy,
                                      const ExpressionPaths& expressions,
                                      const FaceAtlas& face) {
  auto* actor = new (std::nothrow) ActorSprite();
  if (!actor) return nullptr;
  if (!actor->initWithFile(path)) {
    delete actor;
    CCLOG("DeckBuilder actor image missing: %s", path);
    return nullptr;
  }
  actor->autorelease();
  actor->default_texture_ = actor->getTexture();
  auto* cache = Director::getInstance()->getTextureCache();
  auto* files = FileUtils::getInstance();
  const bool notify = files->isPopupNotify();
  files->setPopupNotify(false);
  for (std::size_t i = 0; i < expressions.size(); ++i) {
    const auto& expression_path = expressions[i];
    if (!expression_path.empty() && files->isFileExist(expression_path)) {
      actor->textures_[i] = cache->addImage(expression_path);
    }
  }
  actor->face_ = &face;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  if (files->isFileExist(face.path))
    actor->face_texture_ = cache->addImage(face.path);
#endif
  files->setPopupNotify(notify);
  actor->box_ = box;
  actor->home_ = Vec2(box.x + box.w * 0.5f, ui::Height - box.y - box.h);
  actor->enemy_ = enemy;
  actor->phase_ = box.x * 0.013f;
  const auto size = actor->getContentSize();
  actor->setAnchorPoint(Vec2(0.5f, 0.0f));
  actor->setPosition(actor->home_);
  actor->setScale(std::min(box.w / size.width, box.h / size.height));
  actor->buildMesh();
  actor->expression_glow_ = DrawNode::create();
  actor->expression_glow_->setBlendFunc(BlendFunc::ADDITIVE);
  actor->addChild(actor->expression_glow_, 1);
  actor->weapon_ = DrawNode::create();
  actor->weapon_->setBlendFunc(BlendFunc::ADDITIVE);
  actor->addChild(actor->weapon_, 2);
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  actor->updateShaders(cocos2d::positionTextureColor_vert, kActorFragment);
  actor->flash_uniform_ =
      actor->_programState->getUniformLocation("u_hitFlash");
  actor->premultiplied_uniform_ =
      actor->_programState->getUniformLocation("u_premultiplied");
  actor->rim_uniform_ = actor->_programState->getUniformLocation("u_lowHealth");
  actor->texel_uniform_ = actor->_programState->getUniformLocation("u_texel");
#endif
  actor->showExpression(Expression::Idle);
  actor->drawExpression(1.0f, 0.0f);
  actor->pose(0, 0, 0);
  return actor;
}

void ActorSprite::setExpression(Expression expression) {
  if (fallen_) return;
  showExpression(expression);
  expression_hold_ = expression == Expression::Victory ? 0.0f : 0.34f;
}

void ActorSprite::frameFace(const Vec2& position, float width) {
  const auto size = getContentSize();
  const float scale = width / (face_->eyes.radius.x * 2.8f);
  const Vec2 face_center(face_->eyes.center.x,
                         size.height - face_->eyes.center.y - 12.0f);
  const Vec2 origin(size.width * 0.5f, 0.0f);
  setScale(scale);
  setPosition(position - (face_center - origin) * scale);
  pose(0.0f, 0.0f, 0.0f);
}

void ActorSprite::setLowHealth(bool low_health) {
  if (low_health_ == low_health) return;
  low_health_ = low_health;
  if (!fallen_ &&
      (expression_ == Expression::Idle || expression_ == Expression::LowHp)) {
    showExpression(low_health_ ? Expression::LowHp : Expression::Idle);
  }
}

void ActorSprite::showExpression(Expression expression) {
  const auto index = static_cast<std::size_t>(expression);
  if (index >= textures_.size()) return;
  expression_ = expression;
  auto* texture =
      textures_[index] ? textures_[index].get() : default_texture_.get();
  if (texture != getTexture()) {
    // Sprite::setTexture installs the standard shader, so keep our state across
    // the swap.
    cocos2d::RefPtr<cocos2d::backend::ProgramState> shader(_programState);
    _renderMode = RenderMode::QUAD;
    setTexture(texture);
    const auto size = texture->getContentSize();
    setTextureRect(Rect(0.0f, 0.0f, size.width, size.height));
    setScale(std::min(box_.w / size.width, box_.h / size.height));
    setProgramState(shader.get());
    buildMesh();
  }
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  const float premultiplied = texture->hasPremultipliedAlpha() ? 1.0f : 0.0f;
  const Vec2 texel(3.0f / static_cast<float>(texture->getPixelsWide()),
                   3.0f / static_cast<float>(texture->getPixelsHigh()));
  _programState->setUniform(premultiplied_uniform_, &premultiplied,
                            sizeof(premultiplied));
  _programState->setUniform(texel_uniform_, &texel, sizeof(texel));
#endif
  setFaceFrame(textures_[index].get() != nullptr);
}

void ActorSprite::setFaceFrame(bool using_full_expression) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  int frame = -1;
  float amount = 1.0f;
  float squint = 0.0f;
  float jaw = 0.0f;
  if (!using_full_expression) {
    switch (expression_) {
      case Expression::Idle:
        break;
      case Expression::Attack:
        frame = 0;
        squint = 0.45f;
        jaw = -0.31f;
        break;
      case Expression::Hurt:
        frame = 1;
        squint = 1.35f;
        jaw = -0.46f;
        break;
      case Expression::Guard:
        frame = 2;
        squint = 0.32f;
        jaw = 0.44f;
        break;
      case Expression::Defeat:
        frame = 3;
        squint = 2.1f;
        jaw = -0.57f;
        break;
      case Expression::LowHp:
        frame = 1;
        amount = 0.76f;
        squint = 0.75f;
        jaw = -0.2f;
        break;
      case Expression::Victory:
        frame = 2;
        squint = 0.18f;
        jaw = 0.27f;
        break;
    }
  }
  const bool use_photo = frame >= 0 && face_texture_;
  const auto set = [this](const char* name, const auto& value) {
    _programState->setUniform(_programState->getUniformLocation(name), &value,
                              sizeof(value));
  };
  const Vec3 control(use_photo ? amount : 0.0f, squint, jaw);
  set("u_faceControl", control);

  // Bind an ordinary texture even in idle so all sampler units stay complete.
  auto* photo = face_texture_ ? face_texture_.get() : default_texture_.get();
  _programState->setTexture(_programState->getUniformLocation("u_faceAtlas"), 1,
                            photo->getBackendTexture());
  if (frame < 0) return;

  const auto area = [](const FaceBand& band) {
    return Vec4(band.center.x, band.center.y, band.radius.x, band.radius.y);
  };
  const Vec2 size(static_cast<float>(getTexture()->getPixelsWide()),
                  static_cast<float>(getTexture()->getPixelsHigh()));
  set("u_baseSize", size);
  set("u_eyeArea", area(face_->eyes));
  set("u_mouthArea", area(face_->mouth));
  if (!use_photo) return;

  static constexpr float kAtlasSize = 1254.0f;
  const Vec2 tile(static_cast<float>(frame % 2) * 0.5f,
                  static_cast<float>(frame / 2) * 0.5f);
  const FaceFrame& anchors = face_->frames[static_cast<std::size_t>(frame)];
  const Vec2 eyes = tile + anchors.eyes / kAtlasSize;
  const Vec2 mouth = tile + anchors.mouth / kAtlasSize;
  const auto scale = [](const FaceBand& band) {
    return Vec2(band.photo_radius.x / std::max(1.0f, band.radius.x),
                band.photo_radius.y / std::max(1.0f, band.radius.y)) /
           kAtlasSize;
  };
  const Vec2 eye_scale = scale(face_->eyes);
  const Vec2 mouth_scale = scale(face_->mouth);
  set("u_photoPoints", Vec4(eyes.x, eyes.y, mouth.x, mouth.y));
  set("u_photoScale",
      Vec4(eye_scale.x, eye_scale.y, mouth_scale.x, mouth_scale.y));
#else
  (void)using_full_expression;
#endif
}

void ActorSprite::drawExpression(float progress, float windup) {
  const auto size = getContentSize();
  const float inverse_scale = 1.0f / getScale();
  const Vec2 center(size.width * 0.5f, size.height * 0.52f);
  expression_glow_->clear();
  if (low_health_ && !fallen_) {
    const float pulse = 0.15f + 0.08f * std::sin(phase_);
    const Vec2 feet(center.x, size.height * 0.04f);
    ring(expression_glow_, feet, size.width * 0.47f, 0.18f,
         inverse_scale * 3.0f, tint(Color3B(189, 26, 53), pulse));
  }
  if (expression_ == Expression::Attack && windup > 0.01f) {
    const Vec2 hand = center + Vec2(direction_ * size.width * 0.21f, 0);
    expression_glow_->drawDot(hand, inverse_scale * (15.0f + 18.0f * windup),
                              tint(Color3B(255, 172, 83), 0.21f * windup));
    expression_glow_->drawDot(hand, inverse_scale * 4.0f,
                              tint(Color3B::WHITE, 0.63f * windup));
  } else if (expression_ == Expression::Guard && progress < 1.0f) {
    const Vec2 torso = center - Vec2(0.0f, size.height * 0.10f);
    ring(expression_glow_, torso, size.width * (0.40f + 0.19f * progress),
         0.91f, inverse_scale * 2.5f,
         tint(Color3B(110, 198, 255), 0.57f * (1.0f - progress)));
  }
  const bool struck =
      expression_ == Expression::Hurt || expression_ == Expression::Defeat;
  const float flash = struck ? 1.0f - smooth(progress * 3.8f) : 0.0f;
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  _programState->setUniform(flash_uniform_, &flash, sizeof(flash));
  const float rim = low_health_ ? 0.46f + 0.13f * std::sin(phase_) : 0.0f;
  _programState->setUniform(rim_uniform_, &rim, sizeof(rim));
#else
  if (flash > 0.0f) {
    expression_glow_->drawDot(center, inverse_scale * 35.0f,
                              tint(Color3B::WHITE, flash * 0.55f));
  }
#endif
}

void ActorSprite::buildMesh() {
  for (int row = 0; row <= kRows; ++row) {
    for (int column = 0; column <= kColumns; ++column) {
      const float u = static_cast<float>(column) / kColumns;
      const float v = static_cast<float>(row) / kRows;
      auto& vertex = vertices_[row * (kColumns + 1) + column];
      vertex.texCoords.u = _quad.bl.texCoords.u +
                           (_quad.br.texCoords.u - _quad.bl.texCoords.u) * u;
      vertex.texCoords.v = _quad.bl.texCoords.v +
                           (_quad.tl.texCoords.v - _quad.bl.texCoords.v) * v;
    }
  }
  unsigned index = 0;
  for (int row = 0; row < kRows; ++row) {
    for (int column = 0; column < kColumns; ++column) {
      const auto bottom =
          static_cast<unsigned short>(row * (kColumns + 1) + column);
      const auto right = static_cast<unsigned short>(bottom + 1);
      const auto above = static_cast<unsigned short>(bottom + kColumns + 1);
      const auto diagonal = static_cast<unsigned short>(above + 1);
      for (auto corner : {bottom, right, above, right, diagonal, above})
        indices_[index++] = corner;
    }
  }
  _polyInfo.setTriangles({vertices_.data(), indices_.data(),
                          static_cast<unsigned>(vertices_.size()),
                          static_cast<unsigned>(indices_.size())});
  _renderMode = RenderMode::POLYGON;
  updateColor();
}

void ActorSprite::pose(float lean, float squash, float arm, float chest_lift) {
  const auto size = getContentSize();
  const float breath = std::sin(phase_);
  for (int row = 0; row <= kRows; ++row) {
    const float y = static_cast<float>(row) / kRows;
    const float upperBody = y * y;
    const float shoulders = std::max(0.0f, 1.0f - std::abs(y - 0.58f) * 2.8f);
    const float cloth_wave = std::sin(phase_ * 1.6f + y * 3.0f) * shoulders;
    for (int column = 0; column <= kColumns; ++column) {
      const float x = static_cast<float>(column) / kColumns;
      const float nearArm = (enemy_ ? 1.0f - x : x) * shoulders;
      const float cloth = (1.0f - x) * cloth_wave;
      auto& vertex = vertices_[row * (kColumns + 1) + column];
      vertex.vertices =
          Vec3(size.width *
                   (x + upperBody * (lean + breath * 0.017f) + arm * nearArm +
                    0.012f * cloth + (x - 0.5f) * shoulders * chest_lift),
               size.height * (y + upperBody * (squash + breath * 0.010f) +
                              std::abs(arm) * nearArm * 0.32f +
                              shoulders * chest_lift * 0.32f),
               0.0f);
    }
  }
}

void ActorSprite::previewIdle(float dt) {
  phase_ += std::min(dt, 0.05f) * 1.64f;
  const float breath = std::sin(phase_);
  const float weight_shift = std::sin(phase_ * 0.43f);
  const float shoulder = std::sin(phase_ + 0.22f);
  pose(weight_shift * 0.009f, 0.008f * breath, 0.009f * shoulder,
       0.023f * breath);
}

float ActorSprite::contactTime(Gesture gesture) {
  switch (gesture) {
    case Gesture::Strike:
      return 0.34f;
    case Gesture::Heavy:
    case Gesture::Combo:
      return 0.45f;
    case Gesture::Charge:
      return 0.49f;
    case Gesture::Hammer:
      return 0.59f;
    case Gesture::ShieldRush:
      return 0.34f;
    case Gesture::Pounce:
      return 0.29f;
    case Gesture::Cast:
      return 0.38f;
    case Gesture::Guard:
      return 0.21f;
    case Gesture::Hit:
      return 0.0f;
    case Gesture::Fall:
      return 0.0f;
  }
  return 0.0f;
}

void ActorSprite::animate(Gesture gesture, float direction, float reach) {
  if (fallen_) return;
  gesture_ = gesture;
  elapsed_ = 0;
  direction_ = direction;
  reach_ = reach;
  switch (gesture) {
    case Gesture::Strike:
      duration_ = 0.67f;
      break;
    case Gesture::Heavy:
      duration_ = 0.78f;
      break;
    case Gesture::Combo:
      duration_ = 0.91f;
      break;
    case Gesture::Charge:
      duration_ = 0.78f;
      break;
    case Gesture::Hammer:
      duration_ = 0.98f;
      break;
    case Gesture::ShieldRush:
      duration_ = 0.66f;
      break;
    case Gesture::Pounce:
      duration_ = 0.57f;
      break;
    case Gesture::Cast:
      duration_ = 0.58f;
      break;
    case Gesture::Guard:
      duration_ = 0.40f;
      break;
    case Gesture::Hit:
      duration_ = 0.25f;
      break;
    case Gesture::Fall:
      duration_ = 0.57f;
      fallen_ = true;
      break;
  }
}

void ActorSprite::drawWeapon(float windup, float follow_through) {
  weapon_->clear();
  const bool hammer =
      gesture_ == Gesture::Hammer || gesture_ == Gesture::Charge;
  const bool sword = gesture_ == Gesture::Strike ||
                     gesture_ == Gesture::Heavy || gesture_ == Gesture::Combo;
  if (!hammer && !sword && gesture_ != Gesture::ShieldRush) return;
  const auto size = getContentSize();
  const float visibility =
      std::clamp((duration_ - elapsed_) * 7.0f, 0.0f, 1.0f);
  const float pixel = 1.0f / getScale();
  const Vec2 grip(
      size.width * (hammer ? 0.37f : 0.27f) +
          direction_ * size.width * follow_through * 0.17f,
      size.height * (0.44f + windup * 0.23f + follow_through * 0.10f));
  if (gesture_ == Gesture::ShieldRush) {
    ring(weapon_, grip + Vec2(direction_ * pixel * 95.0f, size.height * 0.04f),
         pixel * (24.0f + 18.0f * follow_through), 1.35f, pixel * 2.0f,
         tint(Color3B(138, 215, 255), visibility * 0.75f));
    return;
  }
  const float angle = -0.64f + windup * 2.52f - follow_through * 0.40f;
  const Vec2 axis(direction_ * std::cos(angle), std::sin(angle));
  const Vec2 side(-axis.y, axis.x);
  const Vec2 tip = grip + axis * size.height * (hammer ? 0.36f : 0.33f);
  weapon_->drawSegment(grip - axis * pixel * 14.0f, tip,
                       pixel * (hammer ? 3.0f : 1.6f),
                       tint(Color3B(246, 184, 112), visibility * 0.80f));
  if (hammer) {
    const Vec2 head[] = {tip - side * pixel * 25.0f - axis * pixel * 13.0f,
                         tip + side * pixel * 25.0f - axis * pixel * 13.0f,
                         tip + side * pixel * 25.0f + axis * pixel * 13.0f,
                         tip - side * pixel * 25.0f + axis * pixel * 13.0f};
    weapon_->drawPolygon(head, 4,
                         tint(Color3B(124, 59, 30), visibility * 0.56f),
                         pixel * 1.7f, tint(Color3B(255, 162, 89), visibility));
  } else {
    const Vec2 blade[] = {grip - side * pixel * 6.0f, tip,
                          grip + side * pixel * 6.0f};
    weapon_->drawSolidPoly(blade, 3,
                           tint(Color3B(255, 226, 152), visibility * 0.64f));
    weapon_->drawSegment(grip - side * pixel * 9.0f, grip + side * pixel * 9.0f,
                         pixel * 1.5f, tint(Color3B(254, 172, 93), visibility));
  }
}

void ActorSprite::tick(float dt) {
  if (fallen_ && duration_ <= 0) return;
  phase_ += dt * (enemy_ ? 2.8f : 2.3f) * (low_health_ ? 1.7f : 1.0f);
  if (duration_ <= 0) {
    weapon_->clear();
    if (expression_hold_ > 0.0f) {
      expression_hold_ -= dt;
      if (expression_hold_ <= 0.0f)
        showExpression(low_health_ ? Expression::LowHp : Expression::Idle);
    }
    pose(0.0f, expression_ == Expression::Victory ? 0.018f : 0.0f, 0.0f);
    drawExpression(1.0f, 0.0f);
    return;
  }

  elapsed_ += dt;
  const float p = std::min(1.0f, elapsed_ / duration_);
  const float contact = contactTime(gesture_);
  const float action = contact > 0.0f ? elapsed_ / contact : p;
  float windup = gesture_ == Gesture::Charge
                     ? smooth(p / 0.52f) * (1.0f - smooth((p - 0.77f) / 0.23f))
                     : smooth((action - 0.40f) / 0.37f) *
                           (1.0f - smooth((action - 0.77f) / 0.25f));
  const float recovery =
      contact > 0.0f ? smooth((elapsed_ - contact) / (duration_ - contact)) : p;
  float strike = gesture_ == Gesture::Charge
                     ? 0.0f
                     : smooth((action - 0.75f) / 0.25f) * (1.0f - recovery);
  float dash = (0.80f * smooth(action / 0.53f) +
                0.20f * smooth((action - 0.78f) / 0.22f)) *
               (1.0f - recovery);
  if (gesture_ == Gesture::Combo && elapsed_ > contact) {
    const float second = (elapsed_ - contact) / kComboFollowup;
    windup = 0.87f * smooth(second / 0.35f) *
             (1.0f - smooth((second - 0.58f) / 0.42f));
    strike = 1.0f - smooth(second / 0.23f) +
             smooth((second - 0.65f) / 0.35f) *
                 (1.0f - smooth((second - 1.0f) / 1.62f));
    dash = 1.0f - smooth((elapsed_ - contact - kComboFollowup) /
                         (duration_ - contact - kComboFollowup));
  }
  float lean = direction_ * (strike * 0.19f - windup * 0.13f);
  float squash = windup * -0.058f + strike * 0.03f;
  float arm = direction_ * (strike * 0.15f - windup * 0.063f);
  float dx = direction_ * (reach_ * dash - 17 * windup);
  float dy = 14 * strike;
  float rotation = -direction_ * (7 * strike - 4 * windup);
  auto color = Color3B::WHITE;
  const auto fade = [](float value) {
    return static_cast<std::uint8_t>(255.0f - value);
  };
  if (gesture_ == Gesture::Hammer || gesture_ == Gesture::Charge) {
    dy = 34.0f * windup - 18.0f * strike;
    rotation = direction_ * (21.0f * strike - 15.0f * windup);
    lean = direction_ * (0.24f * strike - 0.16f * windup);
  } else if (gesture_ == Gesture::Pounce) {
    dy = 45.0f * std::sin(kPi * std::clamp(action, 0.0f, 1.0f));
    rotation = direction_ * (11.0f * strike - 4.0f * windup);
  } else if (gesture_ == Gesture::Cast || gesture_ == Gesture::Guard) {
    lean = direction_ * 0.13f * strike;
    arm = direction_ * (0.19f * strike + 0.16f * windup);
    squash = -0.053f * strike;
    dx = 11 * direction_ * strike;
    dy = 3 * strike;
    color = gesture_ == Gesture::Cast
                ? Color3B(fade(54 * strike), 255, fade(71 * strike))
                : Color3B(fade(61 * strike), fade(27 * strike), 255);
  } else if (gesture_ == Gesture::Hit || gesture_ == Gesture::Fall) {
    const float recoil =
        gesture_ == Gesture::Fall ? smooth(p) : std::sin(kPi * p);
    lean = direction_ * recoil * (fallen_ ? 0.23f : 0.16f);
    squash = -0.19f * recoil;
    arm = -direction_ * recoil * 0.09f;
    dx = direction_ * 34.0f * recoil + 7.0f * std::sin(36.0f * p) * (1.0f - p);
    dy = -14 * recoil;
    rotation = direction_ * (fallen_ ? 72.0f : 9.0f) * recoil;
    color = Color3B(255, fade(32 * recoil), fade(42 * recoil));
    if (fallen_)
      setOpacity(
          static_cast<std::uint8_t>(255.0f - (enemy_ ? 208.0f : 48.0f) * p));
  }

  setPosition(home_ + Vec2(dx, dy));
  setRotation(rotation);
  setColor(color);
  pose(lean, squash, arm);
  drawWeapon(windup, strike);
  drawExpression(p, windup);
  if (p >= 1.0f) {
    duration_ = 0;
    weapon_->clear();
    if (fallen_ && enemy_) setVisible(false);
  }
}

void BattleMotion::init(Node* battlefield, Node* overlay, bool boss) {
  battlefield_ = battlefield;
  battlefield_origin_ = battlefield->getPosition();
  boss_ = boss;
  atmosphere_ = DrawNode::create();
  atmosphere_->setBlendFunc(BlendFunc::ADDITIVE);
  battlefield_->addChild(atmosphere_, -1);
  vignette_ = Node::create();
  vignette_->setCascadeOpacityEnabled(true);
  overlay->addChild(vignette_, 10);
  const Color4B edge(151, 13, 39, 142);
  const Color4B inside(151, 13, 39, 0);
  const auto add_edge = [&](const Vec2& position, const Size& size,
                            const Vec2& direction) {
    auto* gradient = LayerGradient::create(edge, inside, direction);
    gradient->setContentSize(size);
    gradient->setPosition(position);
    vignette_->addChild(gradient);
  };
  add_edge(Vec2::ZERO, Size(ui::Width, 106.0f), Vec2(0.0f, -1.0f));
  add_edge(Vec2(0.0f, ui::Height - 106.0f), Size(ui::Width, 106.0f),
           Vec2(0.0f, 1.0f));
  add_edge(Vec2::ZERO, Size(121.0f, ui::Height), Vec2(-1.0f, 0.0f));
  add_edge(Vec2(ui::Width - 121.0f, 0.0f), Size(121.0f, ui::Height),
           Vec2(1.0f, 0.0f));
  vignette_->setVisible(false);

  layer_ = Node::create();
  battlefield->addChild(layer_, 4);
  aim_ = DrawNode::create();
  aim_->setBlendFunc(BlendFunc::ADDITIVE);
  layer_->addChild(aim_);
  effects_ = DrawNode::create();
  effects_->setBlendFunc(BlendFunc::ADDITIVE);
  layer_->addChild(effects_);
  for (auto& label : numbers_) {
    label = ui::makeLabel("0123456789-+中毒毒伤护盾格挡", 38);
    numberScale_ = label->getScale();
    label->enableShadow(Color4B(5, 6, 11, 255), Size(2, -2));
    label->getContentSize();
    label->setVisible(false);
    layer_->addChild(label, 2);
  }
}

void BattleMotion::setPoisonedUnits(const std::vector<Vec2>& positions) {
  poisoned_units_ = positions;
}

void BattleMotion::shake(float duration, float strength) {
  shake_duration_ = duration;
  shake_time_ = duration;
  shake_strength_ = strength;
}

void BattleMotion::playerDamaged() {
  vignette_time_ = kVignetteDuration;
  vignette_->setOpacity(255);
  vignette_->setVisible(true);
}

void BattleMotion::updateScreenFeedback(float dt) {
  if (shake_time_ > 0.0f) {
    shake_time_ = std::max(0.0f, shake_time_ - dt);
    const float elapsed = shake_duration_ - shake_time_;
    const float amplitude = shake_strength_ * shake_time_ / shake_duration_;
    battlefield_->setPosition(
        battlefield_origin_ +
        Vec2(amplitude * std::sin(elapsed * 95.0f),
             amplitude * 0.45f * std::sin(elapsed * 133.0f)));
  }
  if (vignette_time_ > 0.0f) {
    vignette_time_ = std::max(0.0f, vignette_time_ - dt);
    const float fade = vignette_time_ / kVignetteDuration;
    vignette_->setOpacity(static_cast<std::uint8_t>(255.0f * fade * fade));
    vignette_->setVisible(vignette_time_ > 0.0f);
  }
}

void BattleMotion::updateAtmosphere() {
  atmosphere_->clear();
  const Color3B color = boss_ ? Color3B(243, 63, 43) : Color3B(236, 201, 139);
  for (int i = 0; i < (boss_ ? 30 : 22); ++i) {
    const float seed = static_cast<float>(i);
    const float phase = seed * 2.39996f;
    const float rise =
        std::fmod(seed * 79.0f + world_time_ * (boss_ ? 30.0f : 13.0f), 374.0f);
    const float edge_fade = std::min(rise, 374.0f - rise) / 45.0f;
    const float alpha = std::min(1.0f, edge_fade) *
                        (0.25f + 0.13f * std::sin(world_time_ + phase));
    const float x = 25.0f + std::fmod(seed * 157.0f, 1230.0f) +
                    std::sin(world_time_ * 0.6f + phase) * 23.0f;
    const Vec2 at(x, 274.0f + rise);
    const float size = 1.2f + static_cast<float>(i % 3) * 0.53f;
    atmosphere_->drawDot(at, size * 2.8f, tint(color, alpha * 0.20f));
    if (boss_) {
      atmosphere_->drawSegment(at - Vec2(2.0f, 6.0f), at, size * 0.55f,
                               tint(color, alpha));
    } else {
      atmosphere_->drawDot(at, size, tint(color, alpha));
    }
  }
}

void BattleMotion::drawPoisonTrails() {
  const Color3B color(139, 237, 100);
  for (const auto& unit : poisoned_units_) {
    for (int i = 0; i < 8; ++i) {
      const float phase = static_cast<float>(i) * 0.7854f;
      const float angle = phase + world_time_ * 2.0f;
      const Vec2 at = unit + Vec2(std::cos(angle) * 64.0f,
                                  -46.0f + (std::sin(angle) + 1.0f) * 17.0f +
                                      std::sin(angle * 2.0f) * 7.0f);
      const float alpha = 0.24f + 0.18f * std::sin(angle);
      effects_->drawDot(at, 6.0f, tint(color, alpha * 0.42f));
      effects_->drawDot(at, 2.0f, tint(color, alpha));
    }
  }
}

void BattleMotion::aim(const Vec2& from, const Vec2& to, Color3B color) {
  aim_->clear();
  if (from.distance(to) < 46) return;
  const float height = std::clamp(from.distance(to) * 0.24f, 27.0f, 109.0f);
  for (int i = 0; i < 20; ++i) {
    const float t = static_cast<float>(i) / 20.0f;
    aim_->drawSegment(arcPoint(from, to, height, t),
                      arcPoint(from, to, height, t + 0.028f), 1.0f + t * 1.9f,
                      tint(color, 0.44f + t * 0.41f));
  }
  const Vec2 direction =
      (to - arcPoint(from, to, height, 0.94f)).getNormalized();
  const Vec2 back = to - direction * 20;
  const Vec2 wing(-direction.y * 8, direction.x * 8);
  const Vec2 points[] = {to, back + wing, back - wing};
  aim_->drawSolidPoly(points, 3, tint(color, 0.89f));
}

void BattleMotion::clearAim() { aim_->clear(); }

void BattleMotion::fire(Impact kind, const Vec2& start, const Vec2& end,
                        float travel, float delay) {
  active_.push_back({kind, start, end, travel, -delay});
}

void BattleMotion::number(const std::string& value, const Vec2& at,
                          Color3B color) {
  auto* label = numbers_[nextNumber_];
  nextNumber_ = (nextNumber_ + 1) % numbers_.size();
  label->stopAllActions();
  label->setVisible(true);
  label->setOpacity(255);
  label->setString(value);
  label->setTextColor(Color4B(color));
  label->setPosition(at);
  label->setScale(numberScale_ * 0.65f);
  label->runAction(Sequence::create(
      Spawn::create(ScaleTo::create(0.13f, numberScale_ * 1.17f),
                    MoveBy::create(0.13f, Vec2(0, 22)), nullptr),
      Spawn::create(ScaleTo::create(0.51f, numberScale_ * 0.86f),
                    MoveBy::create(0.51f, Vec2(5, 44)),
                    Sequence::create(DelayTime::create(0.19f),
                                     FadeOut::create(0.32f), nullptr),
                    nullptr),
      Hide::create(), nullptr));
}

void BattleMotion::tick(float dt, float combat_dt) {
  world_time_ += dt;
  updateAtmosphere();
  updateScreenFeedback(dt);
  if (active_.empty() && poisoned_units_.empty() && !effects_->isVisible())
    return;
  effects_->clear();
  effects_->setVisible(!active_.empty() || !poisoned_units_.empty());
  drawPoisonTrails();
  for (auto& fx : active_) {
    fx.elapsed += combat_dt;
    if (fx.elapsed < 0.0f) continue;
    const auto color = effectColor(fx.kind);
    if (fx.elapsed < fx.travel) {
      const float t = std::clamp(fx.elapsed / fx.travel, 0.0f, 1.0f);
      if (fx.kind == Impact::Catalyst || fx.kind == Impact::Burst) {
        for (int i = 0; i < 13; ++i) {
          const float angle = static_cast<float>(i) * 2.39996f + t * 2.1f;
          const Vec2 axis(std::cos(angle), 0.73f * std::sin(angle));
          const Vec2 mote = fx.end + axis * (103.0f * (1.0f - t) + 4.0f);
          effects_->drawDot(mote, 4.0f + t * 4.0f,
                            tint(color, 0.32f + t * 0.52f));
        }
        ring(effects_, fx.end, 87.0f * (1.0f - t) + 12.0f, 0.73f, 2.0f,
             tint(color, 0.65f));
        continue;
      }
      const auto point = arcPoint(fx.start, fx.end, 92, t);
      for (int i = 8; i >= 0; --i) {
        const float trail = std::max(0.0f, t - static_cast<float>(i) * 0.031f);
        const float weight = 1.0f - static_cast<float>(i) / 9.0f;
        effects_->drawDot(arcPoint(fx.start, fx.end, 92, trail), 12.0f * weight,
                          tint(color, 0.86f * weight));
      }
      if (fx.kind == Impact::Bottle) {
        drawBottle(effects_, point, t * kPi * 3.0f);
      } else {
        effects_->drawDot(point, 5, tint(Color3B::WHITE, 0.94f));
      }
      continue;
    }

    const float p = (fx.elapsed - fx.travel) / impactTime(fx.kind);
    if (p >= 1.0f) continue;
    const auto at = fx.end;
    const bool heavy = fx.kind == Impact::Heavy || fx.kind == Impact::Burst ||
                       fx.kind == Impact::Hammer;
    if (fx.kind == Impact::Hammer) {
      const Vec2 ground = at + Vec2(0.0f, -141.0f);
      ring(effects_, ground, 28.0f + 244.0f * p, 0.23f, 5.0f,
           tint(color, 0.91f * (1.0f - p)));
      ring(effects_, ground, 18.0f + 159.0f * p, 0.26f, 2.3f,
           tint(Color3B(255, 238, 196), 0.86f * (1.0f - p)));
      sparks(effects_, ground + Vec2(0, 38), p, 195.0f, color, 24);
      drawShards(effects_, ground + Vec2(0, 18), p, 202.0f,
                 Color3B(198, 133, 94));
    } else if (fx.kind == Impact::ShieldRush) {
      ring(effects_, at, 24.0f + 110.0f * p, 0.77f, 4.0f,
           tint(color, 0.86f * (1.0f - p)));
      ring(effects_, at, 14.0f + 82.0f * p, 0.85f, 2.5f,
           tint(Color3B(255, 204, 108), 0.95f * (1.0f - p)));
      drawShards(effects_, at, p, 143.0f, Color3B(248, 210, 125));
    } else if (fx.kind == Impact::Ward) {
      const Vec2 shield[] = {at + Vec2(0, 80),    at + Vec2(62, 43),
                             at + Vec2(56, -27),  at + Vec2(0, -76),
                             at + Vec2(-56, -27), at + Vec2(-62, 43)};
      effects_->drawPolygon(shield, 6, tint(color, 0.24f * (1.0f - p)), 2.4f,
                            tint(color, 0.9f * (1.0f - p)));
      Vec2 outer[6];
      for (std::size_t i = 0; i < std::size(outer); ++i) {
        outer[i] = at + (shield[i] - at) * (1.0f + 0.60f * p);
      }
      effects_->drawPolygon(outer, 6, Color4F(0, 0, 0, 0), 1.6f,
                            tint(color, 0.57f * (1.0f - p)));
      ring(effects_, at + Vec2(0, -62), 42 + p * 102, 0.24f, 2.4f,
           tint(color, 0.7f * (1.0f - p)));
    } else if (fx.kind == Impact::Poison || fx.kind == Impact::Burst ||
               fx.kind == Impact::Bottle || fx.kind == Impact::Catalyst) {
      const float size = heavy ? 96.0f : 67.0f;
      for (int i = 0; i < 7; ++i) {
        const float theta =
            static_cast<float>(i) * 2.0f * kPi / 7.0f + p * 2.1f;
        const Vec2 vent(std::cos(theta) * size * p,
                        std::sin(theta) * size * p * 0.72f + p * 38);
        effects_->drawDot(at + vent, (12 + p * 26) * (1.0f - p),
                          tint(color, 0.47f * (1.0f - p)));
        const Vec2 bubble = at + vent * 1.16f + Vec2(0.0f, 20.0f * p);
        const float radius =
            (3.0f + static_cast<float>(i % 3) * 1.7f) * (0.45f + 0.55f * p);
        ring(effects_, bubble, radius, 1.0f, 0.9f,
             tint(color, 0.63f * (1.0f - p)));
      }
      ring(effects_, at, 24 + p * size, 0.72f, 2.3f,
           tint(color, 0.83f * (1.0f - p)));
      if (fx.kind == Impact::Bottle)
        drawShards(effects_, at, p, 110.0f, Color3B(176, 253, 181));
      if (fx.kind == Impact::Burst || fx.kind == Impact::Catalyst) {
        const float flash = 1.0f - smooth(p * 3.6f);
        effects_->drawDot(at, 34.0f + p * 85.0f, tint(color, 0.72f * flash));
        effects_->drawDot(at, 13.0f, tint(Color3B::WHITE, 0.88f * flash));
      }
    } else {
      const float direction = fx.end.x >= fx.start.x ? 1.0f : -1.0f;
      slash(effects_, at, direction, p, heavy ? 140.0f : 105.0f, color);
      if (fx.kind == Impact::Blade || fx.kind == Impact::Heavy)
        drawSlashArc(effects_, at, direction, p, heavy ? 154.0f : 112.0f,
                     color);
      if (heavy) slash(effects_, at + Vec2(6, -6), -direction, p, 98, color);
    }
    sparks(effects_, at, p, heavy ? 176.0f : 94.0f, color, heavy ? 18 : 11);
    if (heavy)
      ring(effects_, at + Vec2(0, -72), 39 + 170 * p, 0.24f, 3.0f,
           tint(color, 0.69f * (1.0f - p)));
  }
  active_.erase(std::remove_if(active_.begin(), active_.end(),
                               [](const Effect& fx) {
                                 return fx.elapsed >=
                                        fx.travel + impactTime(fx.kind);
                               }),
                active_.end());
}
}  // namespace deckbuilder
