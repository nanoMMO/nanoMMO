#include "common/content/automatons.h"

#include <cmath>
#include <cstdint>
#include <functional>
#include <string>

#include "gtest/gtest.h"

#include "common/content/content.h"

namespace {

using nanommo::automatons::Automaton;

const nanommo::Content& Files() {
  static const nanommo::Content& content =
      *new nanommo::Content(*nanommo::ReadContent(NANOMMO_CONTENT));
  return content;
}

// Message of the check after a change to the first automaton, "" for OK.
std::string Check(const std::function<void(Automaton&)>& change) {
  nanommo::automatons::Automatons file = Files().automatons;
  change(*file.mutable_automatons(0));
  return std::string(
      nanommo::CheckAutomatons(file, Files().rig, Files().world).message());
}

nanommo::automatons::Piece* Ball(Automaton& automaton) {
  nanommo::automatons::Piece* piece = automaton.add_pieces();
  piece->set_shape(nanommo::automatons::Piece::BALL);
  piece->mutable_size()->set_x(0.1f);
  piece->mutable_size()->set_y(0.1f);
  piece->mutable_size()->set_z(0.1f);
  return piece;
}

}  // namespace

TEST(Automatons, TownPlacesFourToSixOfThem) {
  int placed = 0;
  for (const nanommo::world::Building& building :
       Files().world.lands(0).town().buildings()) {
    placed += building.has_automaton() ? 1 : 0;
  }
  EXPECT_GE(placed, 4);
  EXPECT_LE(placed, 6);
}

TEST(Automatons, NeedJointsOfTheirOwnOrTheRig) {
  EXPECT_EQ(Check([](Automaton& a) { Ball(a)->set_joint("Head"); }), "");
  EXPECT_NE(Check([](Automaton& a) {
              Ball(a)->set_joint("Tail");
            }).find("a joint Tail"),
            std::string::npos);
  EXPECT_EQ(Check([](Automaton& a) { a.add_spins()->set_joint("Key"); }), "");
  EXPECT_NE(Check([](Automaton& a) {
              a.add_spins()->set_joint("Tail");
            }).find("spins a joint Tail"),
            std::string::npos);
  EXPECT_NE(Check([](Automaton& a) {
              a.add_joints()->set_name("Head");
            }).find("two joints called \"Head\""),
            std::string::npos);
}

TEST(Automatons, StandUpToThreeMetersHigh) {
  EXPECT_EQ(Check([](Automaton& a) { a.set_stand(2.5f); }), "");
  for (const float stand : {-0.1f, 3.5f, std::nanf("")}) {
    EXPECT_NE(Check([stand](Automaton& a) {
                a.set_stand(stand);
              }).find("over the ground, outside [0, 3]"),
              std::string::npos)
        << stand;
  }
}

TEST(Automatons, NeedMovesThatExistAndTakeTime) {
  const auto acts = [](const char* move, unsigned ms) {
    return Check([&](Automaton& a) {
      nanommo::automatons::Act* act = a.add_acts();
      if (*move != '\0') {
        act->add_moves(move);
      }
      act->set_ms(ms);
    });
  };
  EXPECT_EQ(acts("", 500), "");
  EXPECT_NE(acts("", 0).find("takes no time"), std::string::npos);
  EXPECT_NE(acts("juggles", 500).find("juggles"), std::string::npos);
}

TEST(Automatons, TownsPlaceThoseOfTheFile) {
  nanommo::world::World world = Files().world;
  nanommo::world::Building* building =
      world.mutable_lands(0)->mutable_town()->add_buildings();
  building->mutable_automaton()->set_name("violinist");
  EXPECT_TRUE(
      nanommo::CheckAutomatons(Files().automatons, Files().rig, world).ok());
  building->mutable_automaton()->set_name("juggler");
  EXPECT_NE(nanommo::CheckAutomatons(Files().automatons, Files().rig, world)
                .message()
                .find("juggler"),
            std::string::npos);
}

TEST(Automatons, MirroredPiecesGetARightHandCopy) {
  Automaton automaton;
  nanommo::automatons::Piece* piece = Ball(automaton);
  piece->set_joint("LeftHand");
  piece->mutable_from()->set_x(0.7f);
  piece->set_mirrored(true);
  const auto pieces = nanommo::PiecesOf({}, automaton);
  ASSERT_EQ(pieces.size(), 2u);
  EXPECT_EQ(pieces[1].joint(), "RightHand");
  EXPECT_FLOAT_EQ(pieces[1].from().x(), -0.7f);
}

TEST(Automatons, ViolinistPlaysTheTuneTwice) {
  const Automaton* violinist =
      nanommo::FindAutomaton(Files().automatons, "violinist");
  ASSERT_NE(violinist, nullptr);
  const nanommo::automatons::Act& act = violinist->acts(0);
  EXPECT_EQ(act.sound(), "violin");
  // 32 bars of 3/4 at 66 beats a minute, and two held notes.
  const double tune = 32 * 3 * 60000.0 / 66 + 620 + 800;
  EXPECT_NEAR(nanommo::LengthOf(*violinist, act), 2 * tune, 2.0);
  for (const std::string& name : act.moves()) {
    const uint32_t length =
        nanommo::LengthOf(nanommo::FindMove(*violinist, name)->move());
    EXPECT_TRUE(length == 0 || std::abs(length - tune) < 1.0) << name;
  }
}
