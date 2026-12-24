#include "client/figures/emblems.h"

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
