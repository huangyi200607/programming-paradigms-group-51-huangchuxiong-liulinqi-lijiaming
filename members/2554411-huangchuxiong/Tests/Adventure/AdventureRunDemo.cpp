#include <algorithm>
#include <iostream>
#include <stdexcept>

#include "AdventureRun.h"
#include "SoloCombat.h"

using namespace deckbuilder;

namespace {
void check(bool passed, const char* message) {
  if (!passed) throw std::runtime_error(message);
}

void finishChapter(Hero hero, Encounter branch, Card reward) {
  using Phase = AdventureRun::Phase;
  AdventureRun run(hero);
  const auto& starter = ContentCatalog::hero(hero).startingDeck;
  const auto initialDeck = run.battleDeck();
  check(std::equal(initialDeck.begin(), initialDeck.end(), starter.begin(),
                   starter.end()),
        "initial deck must match the selected hero");
  check(run.hp() == run.maxHp() && run.openingHandSize() == 4,
        "bad initial state");
  check(!run.canStart(Encounter::Elite) &&
            !run.canStart(Encounter::Infection) &&
            !run.canStart(Encounter::Boss),
        "only normal battle can start on a fresh run");
  check(!run.claimReward(reward) && !run.skipReward(),
        "reward requires a victory");

  check(run.startBattle(Encounter::Normal), "normal battle is locked");
  check(!run.startBattle(Encounter::Normal), "battle already started");
  check(!run.resolveBattle(branch, true),
        "accepted result for the wrong encounter");
  check(run.resolveBattle(Encounter::Normal, true),
        "normal victory was rejected");
  check(!run.resolveBattle(Encounter::Normal, true),
        "accepted repeated victory");
  check(run.phase() == Phase::Reward && !run.canStart(branch),
        "must resolve the reward first");
  check(!run.claimReward(Card::Slash),
        "accepted a card outside the reward pool");
  check(run.claimReward(reward), "valid reward rejected");
  check(!run.claimReward(reward) && !run.skipReward(),
        "settled the same reward twice");
  check(run.wins() == 1 && run.hasCleared(Encounter::Normal),
        "normal victory not recorded");
  check(run.canStart(Encounter::Elite) && run.canStart(Encounter::Infection) &&
            !run.canStart(Encounter::Boss),
        "branch choices incorrect");

  check(run.startBattle(branch), "branch battle is locked");
  const auto nextDeck = run.battleDeck();
  check(nextDeck.size() == initialDeck.size() + 1,
        "reward did not enter the deck");
  const unsigned openingHandSize = run.openingHandSize();
  check(openingHandSize == 5 &&
            std::find(nextDeck.begin(), nextDeck.begin() + openingHandSize,
                      reward) != nextDeck.begin() + openingHandSize,
        "reward was not drawn in the next battle");
  check(run.resolveBattle(branch, true), "branch victory was rejected");
  check(run.skipReward(), "could not skip reward");
  const Encounter otherBranch =
      branch == Encounter::Elite ? Encounter::Infection : Encounter::Elite;
  check(run.wins() == 2 && run.hasCleared(branch) && run.rewards().size() == 1,
        "skipped reward advanced the wrong state");
  check(!run.canStart(otherBranch) && !run.hasCleared(otherBranch),
        "both branches were counted");

  check(run.canResupply(), "camp must unlock after a branch");
  const auto supply =
      hero == Hero::Guard
          ? (branch == Encounter::Elite ? Card::ShieldBash : Card::WarCry)
          : (branch == Encounter::Elite ? Card::SmokeScreen : Card::Catalyst);
  check(run.branchSupply() == supply, "camp supply does not match the route");
  check(!run.restAtCamp(), "full health should leave the supply available");
  check(run.takeCampCard(), "camp card was rejected");
  check(!run.canResupply() && !run.takeCampCard(),
        "camp allowed a repeat supply");
  check(run.battleDeck()[4] == supply,
        "camp card was not drawn first at the boss");
  check(run.startBattle(Encounter::Boss),
        "boss is locked after completing a branch");
  check(run.resolveBattle(Encounter::Boss, true), "boss victory was rejected");
  check(run.phase() == Phase::Victory && run.wins() == 3 &&
            run.hasCleared(Encounter::Boss),
        "boss victory did not finish the chapter");
  check(!run.claimReward(reward) && !run.canStart(Encounter::Normal),
        "victory must be terminal");
}

void testCampHealing() {
  AdventureRun run(Hero::Guard, Difficulty::Nightmare);
  check(!run.canResupply(), "camp opened before the branch");
  check(run.startBattle(Encounter::Normal), "missing normal fight");
  run.takeDamage(7);
  check(run.resolveBattle(Encounter::Normal, true) && run.skipReward(),
        "normal fight result failed");
  check(run.startBattle(Encounter::Elite), "missing elite fight");
  run.takeDamage(1);
  check(run.resolveBattle(Encounter::Elite, true), "elite result failed");
  check(!run.claimReward(Card::Burst), "elite offered poison branch reward");
  check(run.claimReward(Card::ShieldBash), "elite did not offer shield bash");
  check(run.restAtCamp() && run.hp() == run.maxHp(),
        "rest did not restore HP up to max");
  check(!run.takeCampCard(), "rest allowed an additional camp card");
}

void testSoloRules() {
  using namespace ContentCatalog;
  const auto& guard = heroCards(Hero::Guard);
  const auto& alchemist = heroCards(Hero::Alchemist);
  std::vector<Card> pool(guard.begin(), guard.end());
  pool.insert(pool.end(), alchemist.begin(), alchemist.end());
  std::sort(pool.begin(), pool.end());
  check(std::unique(pool.begin(), pool.end()) - pool.begin() == 18,
        "card pool must contain eighteen distinct cards");
  for (Hero id : {Hero::Guard, Hero::Alchemist}) {
    const auto& owned = heroCards(id);
    for (Encounter fight :
         {Encounter::Normal, Encounter::Elite, Encounter::Infection}) {
      for (Card card : rewardCards(id, fight, Difficulty::Standard)) {
        check(std::find(owned.begin(), owned.end(), card) != owned.end(),
              "cross-hero reward");
      }
    }
  }
  const AdventureRun novice(Hero::Guard, Difficulty::Novice);
  const AdventureRun standard(Hero::Guard);
  const AdventureRun hard(Hero::Alchemist, Difficulty::Nightmare);
  check(novice.hp() == 42 && standard.hp() == 34 && hard.hp() == 30 &&
            heroMaxHp(Hero::Guard, Difficulty::Nightmare) == 32 &&
            heroMaxHp(Hero::Guard, Difficulty::Hell) == 31 &&
            heroMaxHp(Hero::Alchemist, Difficulty::Hell) == 29,
        "wrong starting HP");
  check(novice.campHeal() == 16 && standard.campHeal() == 11 &&
            hard.campHeal() == 8,
        "wrong camp heal");
  check(enemyMaxHp(Encounter::Normal, 0, Difficulty::Novice) == 29 &&
            enemyMaxHp(Encounter::Boss, 0, Difficulty::Nightmare) == 90,
        "wrong enemy HP scaling");

  const auto calm =
      enemyIntent(Encounter::Normal, 0, Difficulty::Standard, 1, 19, 36, false);
  const auto rage =
      enemyIntent(Encounter::Normal, 0, Difficulty::Standard, 2, 18, 36, false);
  const auto spent =
      enemyIntent(Encounter::Normal, 0, Difficulty::Standard, 2, 18, 36, true);
  check(calm.type == IntentType::Attack && calm.amount == 11 && rage.enraged &&
            rage.amount == 19 && spent.type == IntentType::Defend,
        "goblin rage threshold or reset is incorrect");
  const auto charge =
      enemyIntent(Encounter::Boss, 0, Difficulty::Standard, 2, 78, 78, false);
  const auto slam = enemyIntent(Encounter::Boss, 0, Difficulty::Standard, 3, 78,
                                78, false, true);
  const auto phase_two = enemyIntent(Encounter::Boss, 0, Difficulty::Standard,
                                     3, 39, 78, false, true);
  check(charge.type == IntentType::Charge && slam.type == IntentType::Slam &&
            slam.amount == 19 && phase_two.type == IntentType::Slam &&
            phase_two.amount == 23,
        "charge must commit to a slam through the boss phase change");
  check(enemyIntent(Encounter::Elite, 0, Difficulty::Standard, 3, 40, 40, false)
                .type == IntentType::Weaken,
        "elite should cycle a weaken action");

  const auto& smoke = cardInfo(Card::SmokeScreen);
  check(cardInfo(Card::RaiseShield).shield == 6 &&
            cardInfo(Card::ArmorBreak).vulnerable == 2 &&
            cardInfo(Card::WarCry).cost == 1 &&
            cardInfo(Card::VenomBlade).poison == 2 && smoke.shield == 5 &&
            smoke.weak == 1 && smoke.targetsEnemy,
        "card data differs from the printed rules");
  check(nextRoundShield(Hero::Guard, 15) == 12 &&
            nextRoundShield(Hero::Alchemist, 10) == 0 &&
            cardDamage(Card::ShieldBash, 0, 0, false) == 2 &&
            cardDamage(Card::ShieldBash, 12, 0, false) == 12 &&
            cardDamage(Card::ShieldBash, 12, 0, false, true) == 18,
        "shield bash order is wrong");
  check(cardDamage(Card::ArmorBreak, 0, 0, true) == 7 &&
            modifiedDamage(19, true, false) == 14 &&
            modifiedDamage(5, false, true) == 7 && catalystPoison(4) == 8 &&
            cardDamage(Card::Burst, 0, 8, true) == 20,
        "debuff or poison calculation differs");

  AdventureRun wounded(Hero::Guard, Difficulty::Nightmare);
  check(wounded.startBattle(Encounter::Normal), "hard goblin unavailable");
  wounded.takeDamage(12);
  check(wounded.resolveBattle(Encounter::Normal, true) &&
            wounded.skipReward() && wounded.startBattle(Encounter::Elite) &&
            wounded.resolveBattle(Encounter::Elite, true) &&
            wounded.skipReward(),
        "hard run could not advance");
  check(wounded.restAtCamp() && wounded.hp() == 28 &&
            wounded.difficulty() == Difficulty::Nightmare,
        "selected difficulty was lost or healed the wrong amount");
}

void testSurvival() {
  using namespace deckbuilder::solo;
  const auto& simple = ContentCatalog::difficulty(Difficulty::Novice);
  const auto& normal = ContentCatalog::difficulty(Difficulty::Standard);
  const auto& hard = ContentCatalog::difficulty(Difficulty::Nightmare);
  const auto& hell = ContentCatalog::difficulty(Difficulty::Hell);
  check(simple.upperOdds == 60 && simple.middleOdds == 25 &&
            simple.ultimateOddsPerTenThousand == 1000 &&
            normal.upperOdds == 40 && normal.middleOdds == 35 &&
            normal.ultimateOddsPerTenThousand == 800 && hard.upperOdds == 25 &&
            hard.middleOdds == 35 && hard.ultimateOddsPerTenThousand == 500 &&
            hell.upperOdds == 15 && hell.middleOdds == 25 &&
            hell.ultimateOddsPerTenThousand == 300 &&
            hell.enemyHpPercent == 138 && hell.enemyActionPercent == 136 &&
            hell.badgeShield == 1,
        "difficulty probabilities differ");
  check(adjusted(6, Fortune::Upper) == 8 && adjusted(6, Fortune::Middle) == 6 &&
            adjusted(6, Fortune::Lower) == 5 &&
            adjusted(1, Fortune::Lower) == 1,
        "fortune rounding");
  for (Difficulty level : {Difficulty::Novice, Difficulty::Standard,
                           Difficulty::Nightmare, Difficulty::Hell}) {
    AdventureRun run(Hero::Guard, level);
    check(run.startBattle(Encounter::Normal), "difficulty run cannot start");
    run.takeDamage(10);
    check(run.resolveBattle(Encounter::Normal, true),
          "difficulty run cannot finish");
    check(
        run.hp() ==
            run.maxHp() -
                (ContentCatalog::difficulty(level).healsAfterVictory ? 0 : 10),
        "difficulty healing mismatch");
    for (Hero hero : {Hero::Guard, Hero::Alchemist}) {
      for (Encounter encounter :
           {Encounter::Normal, Encounter::Elite, Encounter::Infection}) {
        const auto choices =
            ContentCatalog::rewardCards(hero, encounter, level);
        check(std::find(choices.begin(), choices.end(),
                        encounter == Encounter::Normal
                            ? Card::BloodSiphon
                            : Card::EmergencyHeal) != choices.end(),
              "difficulty removed a healing reward");
      }
    }
    if (level == Difficulty::Hell) {
      check(run.skipReward() && run.startBattle(Encounter::Elite) &&
                run.resolveBattle(Encounter::Elite, true) && run.skipReward() &&
                run.canResupply() && !run.restAtCamp(),
            "hell camp should provide card supplies only");
    }
  }

  Input input{Hero::Guard,
              Difficulty::Hell,
              Encounter::Normal,
              31,
              31,
              0,
              4,
              {Card::Slash, Card::RaiseShield, Card::ShieldBash,
               Card::RaiseShield, Card::Slash, Card::WarCry, Card::RaiseShield,
               Card::BloodSiphon, Card::EmergencyHeal},
              false};
  const auto plan = verifyHell(input, 17);
  check(plan && replayPlan(plan->start, plan->moves),
        "hell certificate cannot be replayed");
  const auto repeat = verifyHell(input, 17);
  check(repeat && repeat->seed == plan->seed &&
            repeat->start.hand == plan->start.hand &&
            repeat->moves.size() == plan->moves.size(),
        "hell seed is not deterministic");
  check(!verifyHell(input, 17, 0), "zero seed budget opened a battle");
  for (const Hero hero : {Hero::Guard, Hero::Alchemist}) {
    const AdventureRun run(hero, Difficulty::Hell);
    const Input opening{
        hero, run.difficulty(),      Encounter::Normal, run.hp(), run.maxHp(),
        0,    run.openingHandSize(), run.battleDeck(),  false};
    const auto ultimate =
        hero == Hero::Guard ? Card::LegionKing : Card::Biohazard;
    bool certified_draw = false;
    for (std::uint64_t seed = 0; seed < 4096; ++seed) {
      const auto start = Combat(opening, seed);
      if (std::find(start.hand.begin(), start.hand.end(),
                    HandCard{ultimate, Fortune::Legendary}) == start.hand.end())
        continue;
      const auto proof = verifyHell(opening, seed, 1);
      if (!proof) continue;
      const auto& hand = proof->start.hand;
      const auto found = std::find(hand.begin(), hand.end(),
                                   HandCard{ultimate, Fortune::Legendary});
      if (found == hand.end()) continue;
      auto combat = proof->start;
      const auto slot = static_cast<std::size_t>(found - hand.begin());
      check(replayPlan(proof->start, proof->moves) && combat.play(slot, -1) &&
                combat.energy == 0 && (combat.king || combat.biohazard),
            "certified hell battle did not permit its drawn ultimate");
      std::cout << "Hell ultimate draw verified for hero "
                << static_cast<int>(hero) << " with seed " << seed << ".\n";
      certified_draw = true;
      break;
    }
    check(certified_draw, "hell verifier did not admit a known ultimate draw");
  }
  for (const auto heal : {Card::BloodSiphon, Card::EmergencyHeal}) {
    const bool in_hand =
        std::any_of(plan->start.hand.begin(), plan->start.hand.end(),
                    [heal](auto card) { return card.card == heal; });
    check(in_hand || std::find(plan->start.draw.begin(), plan->start.draw.end(),
                               heal) != plan->start.draw.end(),
          "hell verification removed a card from the deck");
  }

  for (Difficulty level : {Difficulty::Novice, Difficulty::Standard,
                           Difficulty::Nightmare, Difficulty::Hell}) {
    const auto& tuning = ContentCatalog::difficulty(level);
    std::array<int, 4> histogram{};
    std::optional<Combat> found_ultimate;
    constexpr int trials = 8000;
    for (int seed = 0; seed < trials; ++seed) {
      Combat sampled({Hero::Guard,
                      level,
                      Encounter::Normal,
                      31,
                      31,
                      0,
                      1,
                      {Card::Slash},
                      false},
                     static_cast<std::uint64_t>(seed));
      ++histogram[static_cast<std::size_t>(sampled.hand.front().fortune)];
      if (sampled.hand.size() > 1) {
        ++histogram[3];
        if (!found_ultimate) found_ultimate = sampled;
      }
    }
    const auto close = [&](int index, int odds, int divisor, int tolerance) {
      return std::abs(histogram[static_cast<std::size_t>(index)] -
                      (trials * odds / divisor)) <= tolerance;
    };
    check(close(0, tuning.upperOdds, 100, 170) &&
              close(1, tuning.middleOdds, 100, 170) &&
              close(3, tuning.ultimateOddsPerTenThousand, 10000, 85),
          "sampled draw distribution differs from difficulty tuning");
    check(found_ultimate.has_value(), "no ultimate was drawn");
    check(!found_ultimate->nextRound() && found_ultimate->hand.size() == 2 &&
              found_ultimate->hand.front().card == Card::LegionKing &&
              found_ultimate->hand.back().card == Card::Slash &&
              found_ultimate->play(0, -1) && found_ultimate->king,
          "an unplayed ultimate was not retained alongside the next draw");
    for (int round = 0; round < 300; ++round) {
      check(!found_ultimate->nextRound(), "ultimate was rolled twice");
    }
  }

  Input training{Hero::Alchemist,
                 Difficulty::Hell,
                 Encounter::Normal,
                 14,
                 30,
                 0,
                 8,
                 {},
                 false};
  Combat heals(training, 11);
  heals.hand = {{Card::EmergencyHeal, Fortune::Middle},
                {Card::EmergencyHeal, Fortune::Upper},
                {Card::EmergencyHeal, Fortune::Middle},
                {Card::BloodSiphon, Fortune::Upper}};
  const auto first = heals.play(0, -1);
  check(first && first->healed == 6 && first->gainedShield == 3 &&
            !heals.canPay(0),
        "emergency heal turn cap");
  heals.nextRound();
  heals.hand.insert(heals.hand.begin(), {Card::EmergencyHeal, Fortune::Upper});
  const auto second = heals.play(0, -1);
  check(second && second->healed == 8 &&
            std::none_of(
                heals.hand.begin(), heals.hand.end(),
                [](auto card) { return card.card == Card::EmergencyHeal; }),
        "exhausted emergency heal remained available");
  heals.hp = 19;
  heals.energy = 3;
  heals.units[0].shield = 24;
  heals.hand = {{Card::BloodSiphon, Fortune::Middle}};
  const auto drain = heals.play(0, 0);
  check(drain && drain->hits[0] == 7 && drain->healed == 4 &&
            heals.units[0].shield == 24 && heals.discard.empty(),
        "lifesteal incorrectly interacted with shields or discard");
  heals.energy = 3;
  heals.units[0].poison = 5;
  heals.hand = {{Card::PainFlare, Fortune::Middle}};
  const auto flare = heals.play(0, 0);
  check(flare && flare->poisonDamage == 8 && heals.units[0].poison == 8 &&
            heals.units[0].shield == 24,
        "pain flare did not preserve poison");
  heals.energy = 3;
  heals.units[0].shield = 5;
  heals.hand = {{Card::Biohazard, Fortune::Legendary}};
  check(heals.play(0, -1).has_value() &&
            heals.forecastPoison(heals.units[0]).blocked == 0 &&
            heals.forecastPoison(heals.units[0]).damage == 16,
        "biohazard did not double poison");
  Combat knight({Hero::Guard,
                 Difficulty::Standard,
                 Encounter::Normal,
                 31,
                 31,
                 0,
                 4,
                 {},
                 true},
                11);
  knight.hand = {{Card::LegionKing, Fortune::Legendary}};
  check(knight.play(0, -1).has_value(), "legion king did not activate");
  knight.nextRound();
  knight.units[0].vulnerable = 1;
  knight.hand = {{Card::TwinSlash, Fortune::Middle}};
  const auto slash = knight.play(0, 0);
  check(slash && slash->hits[0] == 10 && slash->hits[1] == 10 &&
            slash->gainedShield == 1,
        "twin slash did not use the persistent buff and vulnerability per hit");

  const Input opening{
      Hero::Guard, Difficulty::Standard, Encounter::Normal, 31, 31, 0, 4, {},
      false};
  const std::array grades{Fortune::Lower, Fortune::Middle, Fortune::Upper};
  const std::array expected_damage{8, 10, 12};
  for (std::size_t i = 0; i < grades.size(); ++i) {
    Combat bash(opening, 11);
    bash.shield = 0;
    bash.hand = {{Card::ShieldBash, grades[i]},
                 {Card::ShieldBash, grades[i]},
                 {Card::ShieldBash, grades[i]}};
    const auto floor = bash.play(0, 0);
    check(floor && floor->hits[0] == 2 && bash.shield == 0,
          "shield bash must work with no shield");
    bash.shield = 10;
    const auto scaled = bash.play(0, 0);
    check(scaled && scaled->hits[0] == expected_damage[i] && bash.shield == 10,
          "shield bash used the wrong percentage or consumed shield");
    bash.shield = 100;
    bash.units[0].vulnerable = 1;
    const auto capped = bash.play(0, 0);
    check(capped && capped->hits[0] == 20 && bash.shield == 100 &&
              bash.energy == 0,
          "shield bash exceeded its cap or consumed shield");
  }
  auto second_battle = opening;
  second_battle.wins = 1;
  second_battle.encounter = Encounter::Infection;
  Combat poison(second_battle, 11);
  poison.hand = {{Card::Catalyst, Fortune::Upper}};
  const auto applied = poison.play(0, 0);
  check(applied && applied->poison == 3, "catalyst could not start a stack");
  poison.units[0].poison = 8;
  poison.units[0].shield = 20;
  poison.hand = {{Card::Burst, Fortune::Upper}};
  const auto burst = poison.play(0, 0);
  check(burst && burst->hits[0] == 25 && burst->blocked == 0 &&
            poison.units[0].poison == 0 && poison.units[0].shield == 20,
        "legendary burst did not bypass shield or clear poison");
  auto& target = poison.units[0];
  target.hp = 3;
  target.shield = 7;
  target.poison = 8;
  const auto tick = poison.tickEnemyPoison(0);
  check(tick.blocked == 0 && tick.damage == 3 && target.hp == 0 &&
            target.shield == 7 && target.poison == 7,
        "normal poison tick did not bypass the shield");

  Combat spore({Hero::Guard,
                Difficulty::Standard,
                Encounter::Infection,
                31,
                31,
                0,
                4,
                {},
                false},
               11);
  spore.round = 2;
  spore.shield = 30;
  check(spore.intent(0).type == IntentType::Vulnerable && spore.endTurn() &&
            spore.vulnerable == 1 && spore.hp == 31 && spore.shield == 12,
        "spore debuff hurt the player directly or consumed shields");
  check(spore.intent(0).amount == 25 && spore.endTurn() && spore.hp == 18 &&
            spore.vulnerable == 0,
        "vulnerability did not amplify one round of damage before shields");
}

void testSmokeTargets() {
  using namespace deckbuilder::solo;
  Combat poisoner({Hero::Alchemist,
                   Difficulty::Standard,
                   Encounter::Elite,
                   29,
                   29,
                   0,
                   4,
                   {},
                   false},
                  80);
  poisoner.hand = {{Card::SmokeScreen, Fortune::Middle}};
  const auto self = poisoner.play(0, -1);
  check(self && self->target == 0 && self->gainedShield == 7 &&
            poisoner.shield == 7 && poisoner.units[0].weak == 1 &&
            poisoner.units[1].weak == 0,
        "self-targeted smoke did not shield the poisoner and weaken the "
        "attacker");
  poisoner.hand = {{Card::SmokeScreen, Fortune::Middle}};
  const auto directed = poisoner.play(0, 1);
  check(
      directed && directed->target == 1 && directed->gainedShield == 5 &&
          poisoner.units[1].weak == 1 && poisoner.shield == 12,
      "enemy-targeted smoke did not shield the poisoner or respect the target");
  poisoner.nextRound();
  check(poisoner.shield == 0, "poisoner incorrectly carried shield");
  poisoner.hand = {{Card::SmokeScreen, Fortune::Middle}};
  const auto next = poisoner.play(0, -1);
  check(next && next->core && next->gainedShield == 7,
        "poison core did not reset on the next turn");
}

void testPoisonerSurvivalCards() {
  using namespace deckbuilder::solo;
  for (const auto level : {Difficulty::Novice, Difficulty::Standard,
                           Difficulty::Nightmare, Difficulty::Hell}) {
    const auto deck = AdventureRun(Hero::Alchemist, level).battleDeck();
    for (const auto card : {Card::FumeWard, Card::DistillRemedy})
      check(std::count(deck.begin(), deck.end(), card) == 1,
            "missing poisoner starter defense or remedy");
  }
  const Input input{Hero::Alchemist,
                    Difficulty::Standard,
                    Encounter::Normal,
                    15,
                    29,
                    0,
                    4,
                    {},
                    false};
  struct Grade {
    Fortune grade;
    int ward;
    int heal;
    int shield;
  };
  for (const auto& sample :
       {Grade{Fortune::Lower, 5, 3, 2}, Grade{Fortune::Middle, 6, 4, 2},
        Grade{Fortune::Upper, 8, 5, 3}}) {
    Combat battle(input, 80);
    battle.hand = {{Card::FumeWard, sample.grade},
                   {Card::DistillRemedy, sample.grade},
                   {Card::EmergencyHeal, Fortune::Middle}};
    check(!battle.playable(0, 0), "ward must target its owner");
    const auto ward = battle.play(0, -1);
    const auto remedy = battle.play(0, -1);
    check(ward && remedy && ward->gainedShield == sample.ward &&
              remedy->healed == sample.heal &&
              remedy->gainedShield == sample.shield && !battle.canPay(0),
          "ward, remedy or shared healing limit differs from card text");
    const int before = battle.shield;
    const int hp = battle.hp;
    check(battle.endTurn() && battle.shield == 0 &&
              battle.hp == hp - std::max(0, 11 - before),
          "enemy hit or turn change removed too much shield");
    battle.shield = 10;
    check(battle.endTurn() && battle.shield == 0,
          "poisoner carried unspent shield after an enemy defend turn");
    battle.hp = battle.maxHp - 1;
    battle.hand = {{Card::EmergencyHeal, Fortune::Middle},
                   {Card::DistillRemedy, sample.grade}};
    battle.draw = {Card::DistillRemedy, Card::EmergencyHeal};
    battle.discard = battle.draw;
    const auto second = battle.play(0, -1);
    check(second && second->healed == 1 && battle.hp == battle.maxHp &&
              battle.hand.empty() && battle.draw.empty() &&
              battle.discard.empty(),
          "combined treatment cap did not exhaust both cards across piles");
    check(Combat(input, 80).shield == 0,
          "new encounter inherited an old shield");
  }
}

void testEnergyAndRelicProgression() {
  using namespace deckbuilder::solo;
  for (const auto level : {Difficulty::Novice, Difficulty::Standard,
                           Difficulty::Nightmare, Difficulty::Hell}) {
    const int badge = ContentCatalog::difficulty(level).badgeShield;
    check(badge > 0 &&
              ContentCatalog::relicInfo(Relic::StrengthBadge, level)
                      .effect.find(std::to_string(badge)) != std::string::npos,
          "badge description differs from opening shield");
    for (const auto hero : {Hero::Guard, Hero::Alchemist}) {
      AdventureRun run(hero, level);
      for (const auto fight :
           {Encounter::Normal, Encounter::Elite, Encounter::Boss}) {
        check(run.startBattle(fight), "cannot start progression fight");
        const int wins = run.wins();
        Combat battle({hero, level, fight, run.hp(), run.maxHp(), wins,
                       run.openingHandSize(), run.battleDeck(), false},
                      42);
        check(
            battle.energy == 3 + wins && battle.maxEnergy == 3 + wins &&
                battle.ring == (wins >= 1) &&
                battle.core == (wins == 2 || hero == Hero::Alchemist) &&
                battle.shield == (wins == 2 || hero == Hero::Guard ? badge : 0),
            "incorrect node rewards or energy");
        battle.hand = {{Card::RaiseShield, Fortune::Middle}};
        check(
            battle.play(0, -1) && battle.endTurn() && battle.energy == 3 + wins,
            "new turn did not refill to the new cap");
        check(run.resolveBattle(fight, true),
              "failed to resolve progression fight");
        if (fight != Encounter::Boss)
          check(run.skipReward() && run.wins() == wins + 1 && !run.skipReward(),
                "skipping cards must grant node rewards exactly once");
      }
    }
  }
  const Input input{
      Hero::Guard, Difficulty::Standard, Encounter::Normal, 34, 34, 0, 4, {},
      false};
  Combat battle(input, 1);
  battle.hand = {{Card::TwinSlash, Fortune::Lower},
                 {Card::ArmorBreak, Fortune::Upper},
                 {Card::ArmorBreak, Fortune::Lower}};
  check(cardCost({Card::LegionKing, Fortune::Legendary}) == 3 &&
            cardCost({Card::Slash, Fortune::Upper}) == 1 &&
            cardCost({Card::ArmorBreak, Fortune::Middle}) == 2 &&
            cardCost(battle.hand[1]) == 2.5f && battle.play(0, 0) &&
            energyText(battle.energy) == "1.5" && !battle.play(0, 0) &&
            battle.play(1, 0) && battle.energy == 0,
        "grade cost, HUD display, or affordability mismatch");
}

void testTurnEndRelicAndHellSlam() {
  using namespace deckbuilder::solo;
  const Input input{
      Hero::Guard, Difficulty::Standard, Encounter::Elite, 34, 34, 1, 4, {},
      false};
  Combat ring(input, 17);
  ring.shield = 0;
  const auto inactive = ring.startEnemyPhase();
  check(inactive && inactive->ringShield == 0 && ring.act(0).hit.damage == 15,
        "the ring triggered without meeting either condition");
  ring.nextRound();
  ring.hand = {{Card::Slash, Fortune::Middle},
               {Card::Slash, Fortune::Middle},
               {Card::Slash, Fortune::Middle}};
  check(ring.play(0, 0) && ring.play(0, 0) && ring.play(0, 0),
        "ring three-card setup failed");
  const auto active = ring.startEnemyPhase();
  check(active && active->ringShield == 3 && ring.shield == 3 &&
            !ring.startEnemyPhase(),
        "the ring must award shield once per valid turn transition");
  ring.nextRound();
  ring.units[0].vulnerable = 1;
  const auto vulnerable = ring.startEnemyPhase();
  check(vulnerable && vulnerable->ringShield == 3 && ring.shield == 6,
        "a living vulnerable enemy should enable a later ring proc");
  ring.nextRound();
  ring.units[0].vulnerable = 0;
  ring.units[0].poison = 1;
  const auto poison = ring.startEnemyPhase();
  check(
      poison && poison->ringShield == 3 && ring.tickEnemyPoison(0).damage == 1,
      "the ring must check poison before the last stack ticks");

  const auto level = Difficulty::Hell;
  check(
      ContentCatalog::enemyMaxHp(Encounter::Boss, 0, level) == 108 &&
          ContentCatalog::enemyIntent(Encounter::Normal, 0, level, 1, 50, 50,
                                      false)
                  .amount == 15 &&
          ContentCatalog::enemyIntent(Encounter::Normal, 0, level, 2, 50, 50,
                                      false)
                  .amount == 12 &&
          ContentCatalog::enemyIntent(Encounter::Boss, 0, level, 2, 108, 108,
                                      false)
                  .amount == 25,
      "Hell health, attack, defense or full-health charge scaled incorrectly");
  for (const auto hero : {Hero::Guard, Hero::Alchemist}) {
    const int hp = ContentCatalog::heroMaxHp(hero, level);
    Combat boss({hero, level, Encounter::Boss, hp, hp, 0, 4, {}, false}, 17);
    boss.units[0].charged = true;
    boss.units[0].hp = boss.units[0].maxHp / 2;
    boss.shield = 0;
    check(boss.intent(0).amount == 28 && boss.intent(0).amount < hp,
          "a Hell slam would one-shot a healthy hero");
    const auto ward = hero == Hero::Guard ? Card::RaiseShield : Card::FumeWard;
    boss.hand = {{ward, Fortune::Lower}, {ward, Fortune::Lower}};
    check(boss.play(0, -1) && boss.play(0, -1) && boss.endTurn() &&
              boss.hp == hp + 10 - 28,
          "two low-grade defense cards did not absorb their share of the slam");
  }
}

void testRetreatAndDefeat() {
  using Phase = AdventureRun::Phase;
  AdventureRun run(Hero::Guard);
  check(run.startBattle(Encounter::Normal), "normal battle is locked");
  run.takeDamage(7);
  check(!run.retreat(Encounter::Boss), "retreated from the wrong encounter");
  check(run.retreat(Encounter::Normal), "retreat failed");
  check(run.phase() == Phase::Map && run.hp() == run.maxHp() - 7 &&
            run.wins() == 0 && run.rewards().empty(),
        "retreat advanced the run or changed HP");
  check(run.startBattle(Encounter::Normal), "cannot retry a retreated battle");
  run.takeDamage(run.maxHp() + 1);
  check(run.hp() == 0 && !run.retreat(Encounter::Normal),
        "zero HP must end the battle");
  check(!run.resolveBattle(Encounter::Normal, true),
        "accepted victory at zero HP");
  check(run.resolveBattle(Encounter::Normal, false) &&
            run.phase() == Phase::Defeat,
        "defeat did not end the run");
  check(!run.canStart(Encounter::Normal) && !run.claimReward(Card::ArmorBreak),
        "defeated run can still advance");

  const AdventureRun fresh(Hero::Alchemist);
  check(fresh.hp() == fresh.maxHp() && fresh.wins() == 0 &&
            fresh.rewards().empty() && fresh.canStart(Encounter::Normal),
        "fresh run inherited previous state");
}
}  // namespace

int main() {
  try {
    auto guard = AdventureRun(Hero::Guard).battleDeck();
    auto alchemist = AdventureRun(Hero::Alchemist).battleDeck();
    std::sort(guard.begin(), guard.end());
    std::sort(alchemist.begin(), alchemist.end());
    check(guard != alchemist, "the two heroes have the same deck composition");

    finishChapter(Hero::Guard, Encounter::Elite, Card::ArmorBreak);
    std::cout << "Guard / Elite: reward drawn and boss defeated.\n";
    finishChapter(Hero::Alchemist, Encounter::Infection, Card::Catalyst);
    std::cout << "Alchemist / Infection: reward drawn and boss defeated.\n";
    testCampHealing();
    std::cout << "Branch rewards, camp choices, and boss intents: passed.\n";
    testSoloRules();
    std::cout << "Solo difficulty, rage, shield carry, poison burst, and camp "
                 "rules: passed.\n";
    testSurvival();
    testSmokeTargets();
    testPoisonerSurvivalCards();
    testEnergyAndRelicProgression();
    testTurnEndRelicAndHellSlam();
    std::cout << "Fortune, healing, ultimate effects and a replayable Hell "
                 "certificate: passed.\n";
    testRetreatAndDefeat();
    std::cout << "Retreat, defeat, and new run: passed.\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "AdventureRunDemo: " << error.what() << '\n';
    return 1;
  }
}
