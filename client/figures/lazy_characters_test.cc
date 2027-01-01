#include "client/figures/lazy_characters.h"

#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include <gtest/gtest.h>

TEST(LazyCharacters, BuildsEachOnceWhenItsFirstAskedFor) {
  int built = 0;
  nanommo::LazyCharacters looks;
  looks.Add(3, [&built] {
    ++built;
    return std::unique_ptr<nanommo::Characters>();
  });
  EXPECT_TRUE(looks.contains(3));
  EXPECT_FALSE(looks.contains(4));
  EXPECT_EQ(looks.Find(4), nullptr);
  EXPECT_EQ(built, 0);
  EXPECT_EQ(looks.Find(3), nullptr);
  EXPECT_EQ(looks.Find(3), nullptr);
  EXPECT_EQ(built, 1);
}

TEST(LazyCharacters, BuildsTheRestOfALand) {
  std::vector<uint32_t> built;
  nanommo::LazyCharacters looks;
  for (const uint32_t id : {3, 5, 8}) {
    looks.Add(id, [&built, id] {
      built.push_back(id);
      return std::unique_ptr<nanommo::Characters>();
    });
  }
  looks.Find(5);

  const std::set<uint32_t> land = {4, 5, 8};
  looks.BuildAll(land);
  looks.BuildAll(land);
  EXPECT_EQ(built, (std::vector<uint32_t>{5, 8}));
}
