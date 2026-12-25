#ifndef DECKBUILDER_CLASSES_BATTLE_SCENE_H_
#define DECKBUILDER_CLASSES_BATTLE_SCENE_H_

#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "BattleMotion.h"
#include "RunState.h"
#include "SoloCombat.h"
#include "Statistics/AdventureHistory.h"
#include "Coop/CoopCombat.h"
#include "Network/NetProtocol.h"

namespace cocos2d {
class EventMouse;
}

namespace deckbuilder {
class BattleScene final : public cocos2d::Scene {
 public:
  static BattleScene* createScene(
      std::shared_ptr<RunState> run, Encounter encounter, bool preview,
      std::shared_ptr<RunState> previewReturnRun = {});
  CREATE_FUNC(BattleScene);
  static BattleScene* createCoopScene(bool isHost,
                                      std::shared_ptr<RunState> run,
                                      Encounter encounter,
                                      std::uint64_t seed);
  using Relic = deckbuilder::Relic;
  struct TeammateStatus {
    Hero hero;
    int hp;
    int max_hp;
    int shield;
    int energy;
    int max_energy;
  };
  // UI-thread entry points for the future multiplayer controller.
  void setTeammateStatus(std::optional<TeammateStatus> status);
  void flashRelic(Relic relic);
  Hero displayHero() const;
#if defined(DECKBUILDER_COMBAT_REPLAY)
  static BattleScene* createReplayFromEnvironment();
#endif

 private:
  struct Enemy {
    std::string name;
    const char* artwork;
    ActorSprite* actor = nullptr;
  };
  struct UnitHud {
    cocos2d::Node* target = nullptr;
    cocos2d::Node* highlight = nullptr;
    cocos2d::Node* floorGlow = nullptr;
    cocos2d::Node* intentPanel = nullptr;
    cocos2d::Label* name = nullptr;
    cocos2d::Label* hp = nullptr;
    cocos2d::Label* status = nullptr;
    cocos2d::Label* intent = nullptr;
    cocos2d::Label* extra_status = nullptr;
    cocos2d::Label* ailments = nullptr;
    std::array<cocos2d::Node*, 7> intent_icons{};
    cocos2d::Sprite* poisonIcon = nullptr;
    cocos2d::Sprite* poisonForecast = nullptr;
    cocos2d::Sprite* extra_icon = nullptr;
    cocos2d::DrawNode* bar = nullptr;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float health = 0.0f;
    float trail = 0.0f;
    float trail_delay = 0.0f;
    bool health_initialized = false;
  };
  struct HandFace {
    cocos2d::Node* node;
    cocos2d::Node* illustration;
    cocos2d::Node* selected;
    cocos2d::Node* dimmed;
    cocos2d::DrawNode* glow;
    std::optional<solo::HandCard> shown;
    int shownShield = -1;
    float glow_amount = 0.0f;
    int handIndex = -1;
  };
  struct Preparation {
    std::optional<solo::Plan> result;
    std::atomic<bool> ready{false};
  };
  struct Cue {
    float delay;
    std::function<void()> action;
  };

  static constexpr float HeroX = 366;
  static constexpr float ArenaFloor = 414;
  static float enemyCenter(std::size_t index, std::size_t count);
  void updatePortrait();

  void prepareBattle();
  void finishPreparation();
  void openArena();
  void setup();
  void buildArena();
  void render();
  void buildHud();
  void buildUnitHud(UnitHud& hud, float x, int target);
  void buildTeammateHud();
  void renderTeammate();
  void renderIntent(UnitHud& hud, EnemyIntent intent, bool poison_finishes);
  void renderHand();
  void renderDeck(cocos2d::Node* root);
  void showRules();
  void toggleRelicDescription(Relic relic, float icon_x);
  void closeRelicDescription();
  static void setHealth(UnitHud& hud, int hp, int max_hp);
  static void tickHealth(UnitHud& hud, float dt);
  static void drawHealth(const UnitHud& hud);
  void updateHand(float dt);
  void showTurnBanner(const std::string& title);
  void refresh();
  void update(float dt) override;
  void onExit() override;
  void cursorMoved(cocos2d::EventMouse* event);
  void selectCard(unsigned index);
  void flyCard(solo::HandCard card, const HandFace& from, float duration);
  void playCard(int target);
  void resolveCard(std::size_t index, int target);
  void endTurn();
  void enemyTurn(std::size_t index);
  void startNextRound();
  void queue(float delay, std::function<void()> action);
  void addLog(const std::string& line);
  void showDeck();
  EnemyIntent enemyIntent(std::size_t index,
                          bool forecast_poison = false) const;
  void resolveEnemyIntent(std::size_t index);
  void showPlayerHit(const solo::Hit& hit, const cocos2d::Vec2& origin,
                     Impact impact, bool heavy);
  void updateActorStatus();
  void heavyImpact(float strength = 7.0f);
  void queueVictory();
  cocos2d::Vec2 impactPoint(int target) const;
  void receiveHit(int target, bool fallen);
  bool battleFinished() const;
  void openResult(bool won);

  std::shared_ptr<RunState> run_;
  std::shared_ptr<RunState> previewReturnRun_;
  Encounter encounter_ = Encounter::Normal;
  bool preview_ = false;
  bool logOpen_ = true;
  bool finished_ = false;
  bool locked_ = false;
  bool deckOpen_ = false;
  int selected_ = -1;
  int hovered_ = -1;
  solo::Combat combat_;
  std::optional<statistics::BattleStatistics> statistics_;
  std::shared_ptr<Preparation> preparation_;
  cocos2d::Node* loading_ = nullptr;
  cocos2d::Node* rules_ = nullptr;
  cocos2d::Node* relic_description_ = nullptr;
  std::optional<Relic> selected_relic_;
  cocos2d::Node* flying_card_ = nullptr;
  std::optional<float> hand_opening_;
  float card_time_ = 0.0f;
  float hit_stop_ = 0.0f;
  std::string message_;
  std::vector<Enemy> enemies_;
  std::deque<std::string> log_;
  std::deque<Cue> cues_;
  std::vector<Relic> relics_;
  std::array<cocos2d::Node*, 3> relic_icons_{};
  cocos2d::Node* board_ = nullptr;
  cocos2d::Node* hud_ = nullptr;
  cocos2d::Node* markers_ = nullptr;
  cocos2d::Node* deckOverlay_ = nullptr;
  cocos2d::Node* turnButton_ = nullptr;
  cocos2d::Node* turnBusy_ = nullptr;
  cocos2d::Label* turn_busy_label_ = nullptr;
  cocos2d::Node* logPanel_ = nullptr;
  cocos2d::Node* hintPanel_ = nullptr;
  cocos2d::Node* turn_banner_ = nullptr;
  cocos2d::Label* banner_title_ = nullptr;
  cocos2d::Node* teammate_panel_ = nullptr;
  cocos2d::Label* teammate_name_ = nullptr;
  cocos2d::Label* teammate_shield_ = nullptr;
  cocos2d::Label* teammate_energy_ = nullptr;
  std::array<cocos2d::Sprite*, 2> teammate_avatars_{};
  cocos2d::Label* roundLabel_ = nullptr;
  cocos2d::Label* energyLabel_ = nullptr;
  cocos2d::Label* drawLabel_ = nullptr;
  cocos2d::Label* discardLabel_ = nullptr;
  cocos2d::Label* logButtonLabel_ = nullptr;
  cocos2d::Label* hintTitle_ = nullptr;
  cocos2d::Label* hintDetail_ = nullptr;
  cocos2d::Label* weakness_label_ = nullptr;
  std::array<cocos2d::Label*, 6> logLabels_{};
  UnitHud playerHud_;
  UnitHud teammate_hud_;
  std::optional<TeammateStatus> teammate_;
  std::vector<UnitHud> enemyHud_;
  std::vector<HandFace> handFaces_;
  ActorSprite* heroActor_ = nullptr;
  ActorSprite* portrait_ = nullptr;
  cocos2d::Sprite* portrait_strip_ = nullptr;
  std::optional<ActorSprite::Expression> portrait_expression_;
  BattleMotion motion_;
  std::vector<ui::Box> cardBoxes_;
  std::vector<HandFace*> card_slots_;
  std::string frameLog_;
  double frameWarmupMs_ = 0;
  std::chrono::steady_clock::time_point lastFrame_{};
  std::vector<double> idleFrames_;
  std::vector<double> actionFrames_;
  void setupCoopCombat();
  void pollCoopNetwork();
  void handleCoopMessage(const net::NetMessage& msg);
  void broadcastCoopState();
  void sendCoopBattleReady();
  bool isCoopHost() const { return coopHost_; }
  bool canCoopActLocally() const;
  bool canPlayerPay(std::size_t index) const;
  void coopHostEndP2Turn();
  void coopHostSwitchToP2();
  void refreshCoopTeammate();

  bool coopMode_ = false;
  bool coopHost_ = false;
  int localPlayer_ = 0;
  std::uint64_t coopSeed_ = 0;
  std::optional<coop::CoopCombat> coop_;
  bool coopPending_ = false;
  bool coopDisconnected_ = false;
  std::string coopNotice_;
#if defined(DECKBUILDER_COMBAT_REPLAY)
  struct ScriptedReplay {
    std::array<std::string, 3> actions;
    std::array<Card, 2> rewards;
    Encounter route;
    bool rest;
    std::string captures;
    std::array<bool, ActorSprite::kExpressionCount> captured{};
    bool capturing = false;
    std::size_t stage = 0;
    std::size_t offset = 0;
  };
  void startReplay();
  void replayStep();
  void playScriptedMove();
  void recordReplay(const char* result) const;
  void finishScriptedReplay(bool won);
  void captureReplayExpression(ActorSprite::Expression expression, float dt);
  std::shared_ptr<ScriptedReplay> script_;
  std::vector<solo::Move> proof_moves_;
  std::size_t proof_index_ = 0;
  std::optional<ActorSprite::Expression> capture_expression_;
  float capture_elapsed_ = 0.0f;
  bool replay_ = false;
  float replayTime_ = 0;
#endif
};
}  // namespace deckbuilder

#endif  // DECKBUILDER_CLASSES_BATTLE_SCENE_H_
