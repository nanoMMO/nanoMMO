#include "client/figures/emblems.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/content.h"

TEST(Emblems, EachFactionHasADifferentOneThatFitsItsFlag) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  std::set<nanommo::factions::Emblem> emblems;
  for (const auto& [id, faction] : content.factions) {
    emblems.insert(faction.emblem());
    int quads = 0;
    nanommo::TraceEmblem(
        faction.emblem(), [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
          ++quads;
          for (const Vector2 corner : {a, b, c, d}) {
            EXPECT_LT(Vector2Length(corner), 1.35f) << faction.name();
          }
        });
    EXPECT_GT(quads, 5) << faction.name();
  }
  EXPECT_EQ(emblems.size(), content.factions.size());
}

TEST(Emblems, AreDarkOnALightClothAndPaleOnADarkOne) {
  const auto light = [](Color color) { return color.r + color.g + color.b; };

  EXPECT_LT(light(nanommo::EmblemInk({232, 197, 71, 255})), 300);
  EXPECT_GT(light(nanommo::EmblemInk({217, 58, 73, 255})), 500);
}

TEST(Emblems, AFlagTurnsAllItsPartsToTheSameSide) {
  for (const auto emblem :
       {nanommo::factions::EMBLEM_WHEEL, nanommo::factions::EMBLEM_OLIVE,
        nanommo::factions::EMBLEM_LAUREL}) {
    nanommo::TraceFlag(
        emblem, 4, 3, [](const std::array<Vector2, 4>& quad, nanommo::Thread) {
          const auto turn = [&](int b, int c) {
            return (quad[b].x - quad[0].x) * (quad[c].y - quad[0].y) -
                   (quad[b].y - quad[0].y) * (quad[c].x - quad[0].x);
          };
          EXPECT_LT(turn(1, 2) + turn(2, 3), 0.0f);
        });
  }
}

TEST(Emblems, AFlagIsASwallowtailWithItsEmblemOnTheCloth) {
  float middle = 0.0f;
  float tip = 0.0f;
  int cloth = 0;
  int hem = 0;
  int sewn = 0;
  nanommo::TraceFlag(
      nanommo::factions::EMBLEM_WHEEL, 4, 3,
      [&](const std::array<Vector2, 4>& quad, nanommo::Thread thread) {
        for (const Vector2 corner : quad) {
          EXPECT_LE(std::abs(corner.x), 1.0f);
          EXPECT_GE(corner.y, 0.0f);
          EXPECT_LE(corner.y, 1.0f);
          if (thread == nanommo::Thread::kEmblem) {
            EXPECT_LT(corner.y, 1.0f - nanommo::kFlagNotch - 0.055f);
          }
          if (corner.x == 0.0f && thread == nanommo::Thread::kHem) {
            middle = std::max(middle, corner.y);
          }
          tip = std::max(tip, corner.y);
        }
        ++(thread == nanommo::Thread::kCloth ? cloth
           : thread == nanommo::Thread::kHem ? hem
                                             : sewn);
      });
  EXPECT_EQ(cloth, 12);
  EXPECT_EQ(hem, 4);
  EXPECT_GT(sewn, 5);
  EXPECT_FLOAT_EQ(tip, 1.0f);
  EXPECT_FLOAT_EQ(middle, 1.0f - nanommo::kFlagNotch);
}
