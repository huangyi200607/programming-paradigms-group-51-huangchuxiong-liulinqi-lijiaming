#ifndef DECKBUILDER_COOP_COOP_SESSION_H_
#define DECKBUILDER_COOP_COOP_SESSION_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <deque>

#include "ContentCatalog.h"
#include "Network/NetSession.h"
#include <optional>

namespace deckbuilder {
class AdventureRun;

namespace coop {

class CoopSession {
 public:
  enum class Role { None, Host, Guest };
  enum class State { Idle, WaitingForPeer, Connecting, InRoom, Error };

  static CoopSession& instance();

  void poll();
  void leaveRoom();

  bool createRoom(std::uint16_t port = 7777);
  bool joinRoom(const std::string& ip, std::uint16_t port = 7777);

  void toggleReady();
  bool canStartBattle() const;
  void requestStartBattle();

  bool consumeStartRequest();

  Role role() const { return role_; }
  State state() const { return state_; }
  bool inRoom() const { return state_ == State::InRoom; }
  bool localReady() const { return localReady_; }
  bool remoteReady() const { return remoteReady_; }
  Hero localHero() const { return localHero_; }
  Hero remoteHero() const { return remoteHero_; }
  Encounter encounter() const { return encounter_; }
  std::uint64_t seed() const { return seed_; }
  int localInitialHp() const { return localInitialHp_; }
  int remoteInitialHp() const { return remoteInitialHp_; }
  Difficulty difficulty() const { return difficulty_; }
  void setDifficulty(Difficulty d);
  const std::string& statusText() const { return statusText_; }
  bool popAdventureMessage(net::NetMessage& out);
  void proposeBattle(Encounter encounter);
  void acceptRemoteProposal();
  void rejectRemoteProposal();
  bool hasLocalProposal() const { return localProposal_.has_value(); }
  bool hasRemoteProposal() const { return remoteProposal_.has_value(); }
  Encounter localProposalEncounter() const { return *localProposal_; }
  Encounter remoteProposalEncounter() const { return *remoteProposal_; }
  bool consumePendingStart(Encounter& out);
  void clearProposal();
  void submitCampChoice(const std::string& choice, int index = -1);
  bool hasLocalCampChoice() const { return !localCampChoice_.empty(); }
  bool hasRemoteCampChoice() const { return !remoteCampChoice_.empty(); }
  const std::string& localCampChoice() const { return localCampChoice_; }
  const std::string& remoteCampChoice() const { return remoteCampChoice_; }
  int localCampChoiceIndex() const { return localCampChoiceIndex_; }
  int remoteCampChoiceIndex() const { return remoteCampChoiceIndex_; }
  void clearCampChoices();
  void markLocalRewardChoice();
  void markRemoteRewardChoice();
  bool hasLocalRewardChoice() const { return localRewardChoice_; }
  bool hasRemoteRewardChoice() const { return remoteRewardChoice_; }
  void clearRewardChoices();

 private:
  CoopSession() = default;

  void handleEvent(const net::NetSession::Event& event);
  void sendRoomState();
  void setError(const std::string& text);

  Role role_ = Role::None;
  State state_ = State::Idle;
  bool localReady_ = false;
  bool remoteReady_ = false;
  Hero localHero_ = Hero::Guard;
  Hero remoteHero_ = Hero::Alchemist;
  Encounter encounter_ = Encounter::Normal;
  std::uint64_t seed_ = 0;
  int localInitialHp_ = 80;
  int remoteInitialHp_ = 70;
  bool startRequested_ = false;
  std::string statusText_ = "未连接";
  std::deque<net::NetMessage> adventureMessages_;
  Difficulty difficulty_ = Difficulty::Standard;
  std::optional<Encounter> localProposal_;
  std::optional<Encounter> remoteProposal_;
  std::optional<Encounter> pendingStart_;
  std::string localCampChoice_;
  std::string remoteCampChoice_;
  int localCampChoiceIndex_ = -1;
  int remoteCampChoiceIndex_ = -1;
  bool localRewardChoice_ = false;
  bool remoteRewardChoice_ = false;
};

}  // namespace coop
}  // namespace deckbuilder

#endif