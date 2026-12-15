#include "client/ui/map.h"

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "gtest/gtest.h"

namespace {

Color PixelAt(const Image& image, int across, int down) {
  return static_cast<const Color*>(image.data)[down * image.width + across];
}

bool Same(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

}  // namespace

TEST(Map, PaintsTheSeaRoundTheLandFromAbove) {
  const nanommo::Terrain island(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));
  // What the renderer would draw of the land, here one colour.
  constexpr Color kLand{90, 140, 60, 255};
  Image overhead = GenImageColor(64, 64, kLand);
  Image image = nanommo::DrawLand(island, 0, overhead);
  UnloadImage(overhead);
  const int size = 512 * nanommo::LandMap::kPixelsPerMetre;
  ASSERT_EQ(image.width, size);
  ASSERT_EQ(image.height, size);

  // The corner is deep sea, and the middle, where players start, is land.
  EXPECT_TRUE(Same(PixelAt(image, 0, 0), nanommo::LookOf(0).sea.deep));
  EXPECT_TRUE(Same(PixelAt(image, size / 2, size / 2), kLand));
  UnloadImage(image);
}
