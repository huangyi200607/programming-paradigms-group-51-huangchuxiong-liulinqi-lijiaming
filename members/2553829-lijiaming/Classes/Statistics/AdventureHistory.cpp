#include "AdventureHistory.h"
#include "Expansion/Persistence/EventStateCodec.h"

#include <charconv>
#include <iterator>
#include <locale>
#include <sstream>
#include <utility>

namespace deckbuilder::statistics {
namespace {
using persistence::FileStatus;
constexpr char HistoryKind[] = "DeckBuilderHistory";
constexpr unsigned HistoryVersion = 2;

bool readCounter(std::istream& in, std::uint64_t& value) {
  std::string token;
  if (!(in >> token)) return false;
  const char* const end = token.data() + token.size();
  const auto parsed = std::from_chars(token.data(), end, value);
  return parsed.ec == std::errc{} && parsed.ptr == end;
}
}  // namespace

BattleStatistics::BattleStatistics(Encounter encounter)
    : summary_{encounter, false, 0, 0} {}

void BattleStatistics::cardPlayed(const solo::PlayResult& result) {
  if (finished_) return;
  ++summary_.cardsPlayed;
  for (int hit : result.hits) summary_.cardDamage += hit;
  summary_.poisonDamage += result.poisonDamage;
  summary_.healing += result.healed;
}

void BattleStatistics::poisonTick(const solo::Hit& hit) {
  if (!finished_) summary_.poisonDamage += hit.damage;
}

void BattleStatistics::enemyAction(const solo::EnemyAction& action) {
  if (finished_) return;
  summary_.damageTaken += action.hit.damage;
  summary_.blocked += action.hit.blocked;
}

std::optional<BattleSummary> BattleStatistics::finish(const solo::Combat& combat) {
  if (finished_ || combat.encounter != summary_.encounter ||
      combat.won() == combat.lost())
    return std::nullopt;
  finished_ = true;
  summary_.won = combat.won();
  summary_.rounds = combat.round;
  summary_.finalHp = combat.hp;
  return summary_;
}

bool validBattleSequence(const AdventureHistory& history) {
  if ((history.hero != Hero::Guard && history.hero != Hero::Alchemist) ||
      history.difficulty < Difficulty::Novice ||
      history.difficulty > Difficulty::Hell || history.battles.size() > 3)
    return false;
  const int maxHp = ContentCatalog::heroMaxHp(history.hero, history.difficulty);
  for (std::size_t i = 0; i < history.battles.size(); ++i) {
    const auto& battle = history.battles[i];
    if (battle.rounds <= 0 || battle.finalHp < 0 || battle.finalHp > maxHp ||
        battle.won != (battle.finalHp > 0) ||
        (!battle.won && i + 1 != history.battles.size()))
      return false;
    if (i == 0 && battle.encounter != Encounter::Normal) return false;
    if (i == 1 && battle.encounter != Encounter::Elite &&
        battle.encounter != Encounter::Infection)
      return false;
    if (i == 2 && battle.encounter != Encounter::Boss) return false;
  }
  return true;
}

bool validHistory(const AdventureHistory& history) {
  if (!validBattleSequence(history) || history.battles.empty() ||
      (history.battles.size() < 3 && history.battles.back().won))
    return false;
  if (!history.events) return true;
  if (!expansion::events::EventManager::restore(*history.events)) return false;
  for (std::size_t node = 0; node < history.events->slots.size(); ++node)
    if (history.events->slots[node].event && history.battles.size() < node + 2) return false;
  return true;
}

void writeBattle(std::ostream& out, const BattleSummary& battle) {
  out << static_cast<int>(battle.encounter) << ' ' << battle.won << ' '
      << battle.rounds << ' ' << battle.finalHp << ' ' << battle.cardsPlayed
      << ' ' << battle.cardDamage << ' ' << battle.poisonDamage << ' '
      << battle.damageTaken << ' ' << battle.healing << ' ' << battle.blocked
      << '\n';
}

bool readBattle(std::istream& in, BattleSummary& battle) {
  int encounter, won;
  if (!(in >> encounter >> won >> battle.rounds >> battle.finalHp) ||
      (won != 0 && won != 1) || !readCounter(in, battle.cardsPlayed) ||
      !readCounter(in, battle.cardDamage) || !readCounter(in, battle.poisonDamage) ||
      !readCounter(in, battle.damageTaken) || !readCounter(in, battle.healing) ||
      !readCounter(in, battle.blocked))
    return false;
  battle.encounter = static_cast<Encounter>(encounter);
  battle.won = won == 1;
  return true;
}

FileStatus saveHistory(const std::filesystem::path& path,
                       const AdventureHistory& history) {
  if (!validHistory(history)) return FileStatus::Corrupt;
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << static_cast<int>(history.hero) << ' '
      << static_cast<int>(history.difficulty) << ' ' << history.battles.size() << '\n';
  for (const auto& battle : history.battles) writeBattle(out, battle);
  if (history.events) out << expansion::events::encodeEventState(*history.events);
  return persistence::writeRecord(path, HistoryKind, out.str(),
                                  history.events ? HistoryVersion : 1);
}

HistoryRead loadHistory(const std::filesystem::path& path) {
  auto record = persistence::readRecord(path, HistoryKind, HistoryVersion);
  if (record.status != FileStatus::Ok) return {record.status, std::nullopt};
  const HistoryRead corrupt{FileStatus::Corrupt, std::nullopt};
  std::istringstream in(record.payload);
  in.imbue(std::locale::classic());
  int hero, difficulty, count;
  if (!(in >> hero >> difficulty >> count) || count < 1 || count > 3)
    return corrupt;
  AdventureHistory history{static_cast<Hero>(hero),
                           static_cast<Difficulty>(difficulty), {}};
  for (int i = 0; i < count; ++i) {
    BattleSummary battle{};
    if (!readBattle(in, battle)) return corrupt;
    history.battles.push_back(battle);
  }
  if (record.version == HistoryVersion) {
    const std::string payload{std::istreambuf_iterator<char>(in),
                              std::istreambuf_iterator<char>()};
    history.events = expansion::events::decodeEventState(payload);
    if (!history.events) return corrupt;
  } else if (!(in >> std::ws).eof()) {
    return corrupt;
  }
  if (!validHistory(history)) return corrupt;
  return {FileStatus::Ok, std::move(history)};
}
}  // namespace deckbuilder::statistics
