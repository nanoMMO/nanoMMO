#include "tools/bot/campus.h"

#include <cstdint>
#include <optional>
#include <set>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "tools/bot/factions.h"

namespace {

using nanommo::Errand;

// The game's: 1 Concordia, 2 Fortuna and 3 Victoria, whose heralds are kinds
// 7, 8 and 9.
constexpr uint32_t kConcordia = 1;
constexpr uint32_t kVictoria = 3;
constexpr uint32_t kVictoriasHerald = 9;
constexpr int kMeadows = 0;

nanommo::Content Content() { return *nanommo::ReadContent(NANOMMO_CONTENT); }

// The bot, player 3, sworn to the faction, in a world where Campus Martius
// has so long left.
nanommo::protocol::World Seen(uint32_t faction, uint32_t left) {
  nanommo::protocol::World seen;
  seen.set_you(3);
  nanommo::protocol::Player* you = seen.add_players();
  you->set_id(3);
  you->set_faction(faction);
  seen.mutable_battle()->set_left(left);
  return seen;
}

}  // namespace

TEST(Campus, ASwornBotGoesToItsHeraldWhileItsOpen) {
  // Victoria's herald, in sight.
  nanommo::protocol::World seen = Seen(kVictoria, 600);
  nanommo::protocol::Npc* herald = seen.add_npcs();
  herald->set_id(12);
  herald->set_kind(kVictoriasHerald);
  herald->set_drawn_x(-8.0f);
  herald->set_drawn_z(4.5f);

  const std::optional<Errand> march = nanommo::March(Content(), seen, kMeadows);
  ASSERT_TRUE(march);
  EXPECT_EQ(march->kind, Errand::Kind::kMarch);
  EXPECT_EQ(march->herald, 12u);
  EXPECT_FLOAT_EQ(march->x, -8.0f);

  // Before it sees Concordia's, to where they stand, with nobody to ask yet.
  const std::optional<Errand> blind =
      nanommo::March(Content(), Seen(kConcordia, 600), kMeadows);
  ASSERT_TRUE(blind);
  EXPECT_EQ(blind->herald, 0u);
  EXPECT_FLOAT_EQ(blind->z, -9.2f);
}

TEST(Campus, NoBotGoesWhileItsClosedOrUnsworn) {
  const nanommo::Content content = Content();
  EXPECT_FALSE(nanommo::March(content, Seen(kVictoria, 0), kMeadows));
  EXPECT_FALSE(
      nanommo::March(content, Seen(kVictoria, nanommo::kLastMarch), kMeadows));
  EXPECT_FALSE(nanommo::March(content, Seen(0, 600), kMeadows));
  // Nor from Campus Martius itself.
  EXPECT_FALSE(
      nanommo::March(content, Seen(kVictoria, 600), nanommo::BattleLand()));
}

TEST(Campus, GoesForTheNearestRivalAlive) {
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, float x) {
    nanommo::protocol::Player* player = seen.add_players();
    player->set_id(id);
    player->set_faction(faction);
    player->set_drawn_x(x);
    return player;
  };
  // One of its own, one sworn to none, and two of Victoria, the nearer dead.
  add(4, kConcordia, 1.0f);
  add(5, 0, 2.0f);
  add(6, kVictoria, 3.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(7, kVictoria, 9.0f);
  EXPECT_EQ(nanommo::FactionOf(seen), kConcordia);
  EXPECT_EQ(nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f), 7u);
  EXPECT_EQ(nanommo::NearestRival(kVictoria, seen, 0.0f, 0.0f), 4u);
  // Before the world says which faction it's in, nobody is its rival.
  EXPECT_EQ(nanommo::NearestRival(0, seen, 0.0f, 0.0f), 0u);
}

TEST(Campus, OneBotInTwoDefendsItself) {
  EXPECT_TRUE(nanommo::Defends(1));
  EXPECT_FALSE(nanommo::Defends(2));
  EXPECT_TRUE(nanommo::Defends(301));
}

TEST(Campus, FightsARivalNearFirst) {
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  nanommo::protocol::Player* rival = seen.add_players();
  rival->set_id(7);
  rival->set_faction(kVictoria);
  rival->set_drawn_x(9.0f);
  EXPECT_EQ(
      nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f, nanommo::kDefend),
      0u);
  rival->set_drawn_x(nanommo::kDefend);
  EXPECT_EQ(
      nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f, nanommo::kDefend),
      7u);
}

TEST(Campus, GoesForAStandardsBossThatIsntItsFactions) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, uint32_t phase) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_faction(faction);
    monster->set_phase(phase);
    return monster;
  };
  // Nothing to go for yet.
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 0u);

  // A warden, a guardian of its own, a guardian of Victoria's that's dead and
  // one that isn't, and a monster that's no boss.
  add(13, kVictoria, 1);
  add(10, 0, 1);
  add(11, kConcordia, 1);
  add(12, kVictoria, 1)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(14, 0, 0);
  // By its number, among the warden and Victoria's living guardian, two
  // numbers in a row to each.
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 1, 0, 0), 10u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 2, 0, 0), 13u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 4, 0, 0), 10u);
  // Victoria's bots go for Concordia's guardian and the warden.
  EXPECT_EQ(nanommo::Objective(content, kVictoria, seen, 2, 0, 0), 11u);
  // Before the world says which faction it's in, nothing.
  EXPECT_EQ(nanommo::Objective(content, 0, seen, 0, 0, 0), 0u);
}

TEST(Campus, EachStandardHasBotsWhoDefendItAndBotsWhoDont) {
  const nanommo::Content content = Content();
  for (const auto& entry : content.factions) {
    const uint32_t faction = entry.first;
    // The four wardens, as Campus Martius opens.
    nanommo::protocol::World seen = Seen(faction, 600);
    for (uint32_t id = 10; id < 14; ++id) {
      nanommo::protocol::Monster* warden = seen.add_monsters();
      warden->set_id(id);
      warden->set_phase(1);
    }
    // The faction's bots of the first hundred, as load.sh numbers them, by
    // the standard each goes for.
    std::set<uint32_t> defended;
    std::set<uint32_t> attacked;
    for (uint32_t number = 1; number <= 100; ++number) {
      if (nanommo::FactionFor(content, number) == faction) {
        (nanommo::Defends(number) ? defended : attacked)
            .insert(nanommo::Objective(content, faction, seen, number, 0, 0));
      }
    }
    const std::set<uint32_t> all = {10, 11, 12, 13};
    EXPECT_EQ(defended, all) << "faction " << faction;
    EXPECT_EQ(attacked, all) << "faction " << faction;
  }
}

TEST(Campus, StormsTheTowersOnceItsFactionHoldsTwoStandards) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  // The game's Tower is kind 7. A warden, Victoria's tower near and its
  // tower nearer that's down, Fortuna's tower further, and one of
  // Concordia's own, nearest.
  const auto add = [&seen](uint32_t id, uint32_t kind, uint32_t faction,
                           float x) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_kind(kind);
    monster->set_faction(faction);
    monster->set_drawn_x(x);
    return monster;
  };
  add(10, 5, 0, 0.0f)->set_phase(1);
  add(20, 7, kVictoria, 12.0f);
  add(21, 7, kVictoria, 8.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(22, 7, 2, 20.0f);
  add(23, 7, kConcordia, 1.0f);

  // Holding one standard, it goes for the warden.
  (*seen.mutable_battle()->mutable_points())[1] = kConcordia;
  (*seen.mutable_battle()->mutable_points())[2] = kVictoria;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 1u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);

  // Holding two, for the nearest tower standing that isn't its own.
  (*seen.mutable_battle()->mutable_points())[3] = kConcordia;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 2u);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0), 20u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 20u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 19.0f, 0), 22u);

  // With none of the others' left standing, the warden again.
  seen.mutable_monsters(1)->set_motion(nanommo::protocol::MOTION_DEAD);
  seen.mutable_monsters(3)->set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0), 0u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);
}
