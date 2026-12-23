#include "client/figures/drop_models.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "client/figures/characters.h"
#include "client/figures/swords.h"
#include "common/content/content.h"

namespace nanommo {
namespace {

BoundingBox BoxOf(const std::vector<Face>& faces) {
  constexpr float kFar = std::numeric_limits<float>::max();
  BoundingBox box{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
  for (const Face& face : faces) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      box.min = Vector3Min(box.min, corner);
      box.max = Vector3Max(box.max, corner);
    }
  }
  return box;
}

TEST(DropModels, LayForgedItemsOnTheGround) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  int laid = 0;
  for (const auto& [id, item] : content.items.by_id) {
    if (!Forged(item.look())) {
      continue;
    }
    ++laid;
    Characters::ItemFaces faces{.faces = ForgeItem(item.look()),
                                .glowing = ForgeGlow(item.look())};
    LayDown(item, faces);
    std::vector<Face> all = faces.faces;
    all.insert(all.end(), faces.glowing.begin(), faces.glowing.end());
    const BoundingBox box = BoxOf(all);
    const Vector3 size = Vector3Subtract(box.max, box.min);
    EXPECT_NEAR(box.min.y, 0.0f, 0.001f) << item.name();
    EXPECT_NEAR(box.min.x + box.max.x, 0.0f, 0.001f) << item.name();
    EXPECT_NEAR(box.min.z + box.max.z, 0.0f, 0.001f) << item.name();
    EXPECT_GE(std::max(size.x, size.z), 0.28f) << item.name();
    EXPECT_LT(size.y, 0.75f * std::max(size.x, size.z)) << item.name();
    float front = std::numeric_limits<float>::max();
    float back = front;
    for (const Face& face : all) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        float& lowest = corner.z > 0.0f ? front : back;
        lowest = std::min(lowest, corner.y);
      }
    }
    EXPECT_LT(front, 0.02f) << item.name();
    EXPECT_LT(back, 0.02f) << item.name();
  }
  EXPECT_GT(laid, 15);
}

TEST(DropModels, WeaponsStickInTheGroundByTheirHead) {
  const Content content = *ReadContent(NANOMMO_CONTENT);
  const items::Item& spear = content.items.by_id.at(24);
  Characters::ItemFaces faces{.faces = ForgeItem(spear.look())};
  LayDown(spear, faces);
  const BoundingBox box = BoxOf(faces.faces);
  const Matrix planted = HeadDown(spear, box);
  const float head = Vector3Transform({0.0f, 0.0f, box.max.z}, planted).y;
  const float butt = Vector3Transform({0.0f, 0.0f, box.min.z}, planted).y;
  EXPECT_LT(head, -0.05f);
  EXPECT_GT(head, -0.3f);
  EXPECT_GT(butt, 1.0f);

  const items::Item& bone = content.items.by_id.at(3);
  EXPECT_EQ(HeadDown(bone, box).m5, 1.0f);
}

TEST(DropModels, HeapsGrowWithTheGold) {
  std::size_t faces = 0;
  float wide = 0.0f;
  for (const uint32_t gold : {1u, 10u, 60u}) {
    const std::vector<Face> heap = CoinHeap(gold);
    const BoundingBox box = BoxOf(heap);
    EXPECT_GT(heap.size(), faces);
    EXPECT_GT(box.max.x - box.min.x, wide);
    EXPECT_GT(box.min.y, -0.02f);
    EXPECT_LT(box.max.y, 0.25f);
    faces = heap.size();
    wide = box.max.x - box.min.x;
  }
  EXPECT_EQ(CoinHeap(1).size(), CoinHeap(9).size());
}

}  // namespace
}  // namespace nanommo
