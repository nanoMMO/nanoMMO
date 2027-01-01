#include "client/render/corner_cache.h"

#include "gtest/gtest.h"

TEST(CornerCache, WorksOutACornerOnce) {
  nanommo::CornerCache<int> cache;
  int worked = 0;
  const auto work = [&worked] { return ++worked; };
  const Vector3 up{0.0f, 1.0f, 0.0f};
  EXPECT_EQ(cache.Of({1.0f, 2.0f, 3.0f}, up, work), 1);
  EXPECT_EQ(cache.Of({1.0f, 2.0f, 3.0f}, up, work), 1);
  EXPECT_EQ(cache.Of({1.0f, 2.0f, 3.5f}, up, work), 2);
  EXPECT_EQ(cache.Of({1.0f, 2.0f, 3.0f}, {1.0f, 0.0f, 0.0f}, work), 3);
  EXPECT_EQ(worked, 3);
}

TEST(CornerCache, WorksOutTheOriginWithoutANormal) {
  nanommo::CornerCache<int> cache;
  EXPECT_EQ(cache.Of({}, {}, [] { return 7; }), 7);
}
