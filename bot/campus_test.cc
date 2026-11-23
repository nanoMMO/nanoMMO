#include "bot/campus.h"

#include <cstdint>
#include <optional>

#include "content/content.h"
#include "gtest/gtest.h"
#include "terrain/lands.h"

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
  herald->set_x(-8.0f);
  herald->set_z(4.5f);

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
  EXPECT_FLOAT_EQ(blind->z, -1.0f);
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
    player->set_x(x);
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
