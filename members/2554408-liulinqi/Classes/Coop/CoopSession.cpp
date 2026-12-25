#include "Coop/CoopSession.h"
#include <utility>
#include <chrono>

namespace deckbuilder::coop {

CoopSession& CoopSession::instance() {
  static CoopSession session;
  return session;
}

void CoopSession::setError(const std::string& text) {
  state_ = State::Error;
  statusText_ = text;
  localReady_ = false;
  remoteReady_ = false;
}

bool CoopSession::createRoom(std::uint16_t port) {
  net::NetSession::instance().disconnectPeer();
  role_ = Role::Host;
  localHero_ = Hero::Guard;
  remoteHero_ = Hero::Alchemist;
  localReady_ = false;
  remoteReady_ = false;
  startRequested_ = false;
  difficulty_ = Difficulty::Standard; 
  if (!net::NetSession::instance().startHost(port)) {
    setError("创建房间失败：端口被占用");
    return false;
  }
  state_ = State::WaitingForPeer;
  statusText_ = "等待玩家加入，端口 " + std::to_string(port);
  return true;
}

bool CoopSession::joinRoom(const std::string& ip, std::uint16_t port) {
  net::NetSession::instance().disconnectPeer();
  role_ = Role::Guest;
  localHero_ = Hero::Alchemist;
  remoteHero_ = Hero::Guard;
  localReady_ = false;
  remoteReady_ = false;
  startRequested_ = false;
  state_ = State::Connecting;
  statusText_ = "正在连接 " + ip + ":" + std::to_string(port);
  if (!net::NetSession::instance().connectToHost(ip, port)) {
    setError("连接失败，请检查 IP 与防火墙");
    return false;
  }
  return true;
}

void CoopSession::leaveRoom() {
  if (net::NetSession::instance().isConnected()) {
    net::NetMessage bye;
    bye.type = "BYE";
    net::NetSession::instance().send(bye);
  }
  net::NetSession::instance().disconnectPeer();
  role_ = Role::None;
  state_ = State::Idle;
  localReady_ = false;
  remoteReady_ = false;
  startRequested_ = false;
  statusText_ = "未连接";
  difficulty_ = Difficulty::Standard;
  encounter_ = Encounter::Normal;

  adventureMessages_.clear();
  localProposal_.reset();
  remoteProposal_.reset();
  pendingStart_.reset();
  localCampChoice_.clear();
  remoteCampChoice_.clear();
  localCampChoiceIndex_ = -1;
  remoteCampChoiceIndex_ = -1;
  localRewardChoice_ = false;
  remoteRewardChoice_ = false;
}

void CoopSession::sendRoomState() {
  if (role_ != Role::Host) return;
  net::NetMessage msg;
  msg.type = "ROOM_STATE";
  msg.fields["P1_HERO"] = std::to_string(static_cast<int>(localHero_));
  msg.fields["P2_HERO"] = std::to_string(static_cast<int>(remoteHero_));
  msg.fields["P1_READY"] = localReady_ ? "1" : "0";
  msg.fields["P2_READY"] = remoteReady_ ? "1" : "0";
  msg.fields["P1_HP"] =
      std::to_string(ContentCatalog::heroMaxHp(localHero_, difficulty_));
  msg.fields["P2_HP"] =
      std::to_string(ContentCatalog::heroMaxHp(remoteHero_, difficulty_));
  msg.fields["DIFFICULTY"] = std::to_string(static_cast<int>(difficulty_));
  net::NetSession::instance().send(msg);
}

void CoopSession::setDifficulty(Difficulty d) {
  if (role_ != Role::Host) return;
  if (difficulty_ == d) return;
  difficulty_ = d;
  localInitialHp_ = ContentCatalog::heroMaxHp(localHero_, difficulty_);
  remoteInitialHp_ = ContentCatalog::heroMaxHp(remoteHero_, difficulty_);
  sendRoomState();
}

void CoopSession::toggleReady() {
  if (!inRoom()) return;
  localReady_ = !localReady_;
  if (role_ == Role::Host) {
    sendRoomState();
    statusText_ = (localReady_ && remoteReady_) ? "双方已准备，可以开始战斗"
                                                : "等待双方准备";
  } else {
    net::NetMessage msg;
    msg.type = "READY";
    msg.fields["READY"] = localReady_ ? "1" : "0";
    net::NetSession::instance().send(msg);
    statusText_ = localReady_ ? "已准备，等待房主开始" : "已取消准备";
  }
}

bool CoopSession::canStartBattle() const {
  return role_ == Role::Host && inRoom() && localReady_ && remoteReady_;
}

void CoopSession::requestStartBattle() {
  if (!canStartBattle()) return;
  seed_ = static_cast<std::uint64_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
  encounter_ = Encounter::Normal;
  localInitialHp_ = ContentCatalog::heroMaxHp(localHero_, difficulty_);
  remoteInitialHp_ = ContentCatalog::heroMaxHp(remoteHero_, difficulty_);

  net::NetMessage msg;
  msg.type = "START_GAME";
  msg.fields["ENCOUNTER"] = std::to_string(static_cast<int>(encounter_));
  msg.fields["SEED"] = std::to_string(seed_);
  msg.fields["P1_HERO"] = std::to_string(static_cast<int>(localHero_));
  msg.fields["P2_HERO"] = std::to_string(static_cast<int>(remoteHero_));
  msg.fields["P1_HP"] = std::to_string(localInitialHp_);
  msg.fields["P2_HP"] = std::to_string(remoteInitialHp_);
  msg.fields["DIFFICULTY"] = std::to_string(static_cast<int>(difficulty_));
  net::NetSession::instance().send(msg);
  startRequested_ = true;
  statusText_ = "正在进入合作战斗";
}

bool CoopSession::consumeStartRequest() {
  const bool value = startRequested_;
  startRequested_ = false;
  return value;
}

void CoopSession::poll() {
  net::NetSession::Event event;
  while (net::NetSession::instance().pollEvent(event)) handleEvent(event);
}

void CoopSession::handleEvent(const net::NetSession::Event& event) {
  if (event.kind == net::NetSession::Event::Kind::Message) {
    const auto& type = event.message.type;
    if (type == "PROPOSE_BATTLE") {
      if (!remoteProposal_)
        remoteProposal_ = static_cast<Encounter>(
            event.message.getInt("ENCOUNTER", 0));
      return;
    }
    if (type == "ACCEPT_BATTLE") {
      if (role_ == Role::Host)
        pendingStart_ = static_cast<Encounter>(
            event.message.getInt("ENCOUNTER", 0));
      localProposal_.reset();
      return;
    }
    if (type == "REJECT_BATTLE") {
      localProposal_.reset();
      return;
    }
    if (type == "CAMP_CHOICE") {
      remoteCampChoice_ = event.message.get("CHOICE");
      remoteCampChoiceIndex_ = event.message.getInt("INDEX", -1);
      return;
    }
    if (type == "REWARD_CHOICE") {
      remoteRewardChoice_ = true;
      return;
    }
    if (type == "RUN_SYNC" || type == "RUN_ACTION" ||
        type == "COOP_BATTLE_START") {
      adventureMessages_.push_back(event.message);
      return;
    }
  }

  if (event.kind == net::NetSession::Event::Kind::Connected) {
    state_ = State::InRoom;
    localReady_ = false;
    remoteReady_ = false;
    if (role_ == Role::Host) {
      statusText_ = "已连接：等待访客准备";
      sendRoomState();
    } else {
      statusText_ = "已加入房间：等待房主同步";
    }
    return;
  }
  if (event.kind == net::NetSession::Event::Kind::Disconnected) {
    setError("对方已断开连接");
    return;
  }
  if (event.kind == net::NetSession::Event::Kind::Error) {
    setError(event.text);
    return;
  }
  if (event.kind != net::NetSession::Event::Kind::Message) return;

  const auto& msg = event.message;
  if (msg.type == "ROOM_STATE" && role_ == Role::Guest) {
    remoteHero_ =
        static_cast<Hero>(msg.getInt("P1_HERO", static_cast<int>(Hero::Guard)));
    remoteReady_ = msg.getInt("P1_READY", 0) != 0;
    difficulty_ = static_cast<Difficulty>(
        msg.getInt("DIFFICULTY", static_cast<int>(Difficulty::Standard)));
    if (localHero_ != Hero::Guard && localHero_ != Hero::Alchemist)
      localHero_ = Hero::Alchemist;
    remoteInitialHp_ = msg.getInt("P1_HP", remoteInitialHp_);
    localInitialHp_ = ContentCatalog::heroMaxHp(localHero_, difficulty_);
    statusText_ = remoteReady_ ? "房主已准备，请准备"
                               : "已加入房间，等待双方准备";
  } else if (msg.type == "READY" && role_ == Role::Host) {
    remoteReady_ = msg.getInt("READY", 0) != 0;
    sendRoomState();
    statusText_ = (localReady_ && remoteReady_) ? "双方已准备，可以开始战斗"
                                                : "等待双方准备";
  } else if (msg.type == "START_GAME") {
    encounter_ = static_cast<Encounter>(msg.getInt("ENCOUNTER", 0));
    seed_ = msg.getU64("SEED", 0);
    difficulty_ = static_cast<Difficulty>(
        msg.getInt("DIFFICULTY", static_cast<int>(Difficulty::Standard)));
    remoteHero_ = static_cast<Hero>(
        msg.getInt(role_ == Role::Host ? "P2_HERO" : "P1_HERO",
                   static_cast<int>(role_ == Role::Host ? Hero::Alchemist
                                                        : Hero::Guard)));
    remoteInitialHp_ = msg.getInt(role_ == Role::Host ? "P2_HP" : "P1_HP", 70);
    localInitialHp_ = ContentCatalog::heroMaxHp(localHero_, difficulty_);
    startRequested_ = true;
    statusText_ = "开始合作战斗";
  } else if (msg.type == "BYE") {
    setError("对方离开了房间");
  }
}

void CoopSession::markLocalRewardChoice() {
  if (!inRoom()) return;
  if (localRewardChoice_) return;
  localRewardChoice_ = true;
  if (role_ == Role::Guest) {
    net::NetMessage msg;
    msg.type = "REWARD_CHOICE";
    net::NetSession::instance().send(msg);
  }
}

void CoopSession::markRemoteRewardChoice() {
  remoteRewardChoice_ = true;
}

void CoopSession::clearRewardChoices() {
  localRewardChoice_ = false;
  remoteRewardChoice_ = false;
}

void CoopSession::submitCampChoice(const std::string& choice, int index) {
  if (!inRoom()) return;
  if (!localCampChoice_.empty()) return;
  localCampChoice_ = choice;
  localCampChoiceIndex_ = index;
  net::NetMessage msg;
  msg.type = "CAMP_CHOICE";
  msg.fields["CHOICE"] = choice;
  msg.fields["INDEX"] = std::to_string(index);
  net::NetSession::instance().send(msg);
}

void CoopSession::clearCampChoices() {
  localCampChoice_.clear();
  remoteCampChoice_.clear();
  localCampChoiceIndex_ = -1;
  remoteCampChoiceIndex_ = -1;
}

bool CoopSession::popAdventureMessage(net::NetMessage& out) {
    if (adventureMessages_.empty()) return false;
    out = std::move(adventureMessages_.front());
    adventureMessages_.pop_front();
    return true;
}
void CoopSession::proposeBattle(Encounter encounter) {
  if (!inRoom()) return;
  if (localProposal_ || remoteProposal_) return;
  localProposal_ = encounter;
  net::NetMessage msg;
  msg.type = "PROPOSE_BATTLE";
  msg.fields["ENCOUNTER"] = std::to_string(static_cast<int>(encounter));
  net::NetSession::instance().send(msg);
}

void CoopSession::acceptRemoteProposal() {
  if (!remoteProposal_) return;
  const auto enc = *remoteProposal_;
  net::NetMessage msg;
  msg.type = "ACCEPT_BATTLE";
  msg.fields["ENCOUNTER"] = std::to_string(static_cast<int>(enc));
  net::NetSession::instance().send(msg);
  remoteProposal_.reset();
  if (role_ == Role::Host) pendingStart_ = enc;
}

void CoopSession::rejectRemoteProposal() {
  if (!remoteProposal_) return;
  net::NetMessage msg;
  msg.type = "REJECT_BATTLE";
  msg.fields["ENCOUNTER"] =
      std::to_string(static_cast<int>(*remoteProposal_));
  net::NetSession::instance().send(msg);
  remoteProposal_.reset();
}

bool CoopSession::consumePendingStart(Encounter& out) {
  if (!pendingStart_) return false;
  out = *pendingStart_;
  pendingStart_.reset();
  return true;
}

void CoopSession::clearProposal() {
  localProposal_.reset();
  remoteProposal_.reset();
  pendingStart_.reset();
}
}  // namespace deckbuilder::coop