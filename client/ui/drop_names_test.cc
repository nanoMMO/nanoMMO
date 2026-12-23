#include "client/ui/drop_names.h"

#include <cstddef>
#include <string>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"

namespace nanommo {
namespace {

const ItemTable& Items() {
  static const auto* const kItems =
      new ItemTable(ReadContent(NANOMMO_CONTENT)->items);
  return *kItems;
}

TEST(DropNames, AddUpWhatIsTheSame) {
  EXPECT_EQ(SumDrops({{.item = 0, .count = 5},
                      {.item = 3, .count = 1},
                      {.item = 6, .count = 1},
                      {.item = 3, .count = 2},
                      {.item = 0, .count = 7}},
                     Items(), 3),
            (std::vector<std::string>{"3 Bones", "Ash Blade", "12 gold"}));
}

TEST(DropNames, CountWhatDoesntFit) {
  EXPECT_EQ(SumDrops({{.item = 3}, {.item = 6}, {.item = 4}, {.item = 5}},
                     Items(), 3),
            (std::vector<std::string>{"Bone", "Ash Blade", "2 more"}));
}

TEST(DropNames, SpreadUntilNoneOverlaps) {
  std::vector<Box> boxes;
  for (int i = 0; i < 8; ++i) {
    const float x = 10.0f * static_cast<float>(i % 3);
    const float y = 5.0f * static_cast<float>(i % 4);
    boxes.push_back({{x, y}, {x + 60.0f, y + 16.0f}});
  }
  boxes.push_back({{500.0f, 0.0f}, {560.0f, 16.0f}});
  SpreadUp(boxes, 1.0f);
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    EXPECT_FLOAT_EQ(boxes[i].max.y - boxes[i].min.y, 16.0f);
    for (std::size_t j = 0; j < i; ++j) {
      const bool apart = boxes[i].min.x >= boxes[j].max.x ||
                         boxes[j].min.x >= boxes[i].max.x ||
                         boxes[i].min.y >= boxes[j].max.y ||
                         boxes[j].min.y >= boxes[i].max.y;
      EXPECT_TRUE(apart) << i << " and " << j;
    }
  }
  EXPECT_FLOAT_EQ(boxes.back().min.y, 0.0f);
}

}  // namespace
}  // namespace nanommo
