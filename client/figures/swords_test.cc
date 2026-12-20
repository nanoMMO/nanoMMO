#include "client/figures/swords.h"

#include <algorithm>
#include <vector>

#include <gtest/gtest.h>

#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace {

struct Extent {
  float lowest = 1.0f;
  float highest = 0.0f;
  float widest = 0.0f;
};

Extent Measure(const std::vector<nanommo::Face>& faces) {
  Extent extent;
  for (const nanommo::Face& face : faces) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      extent.lowest = std::min(extent.lowest, at.y);
      extent.highest = std::max(extent.highest, at.y);
      extent.widest = std::max(extent.widest, std::abs(at.x));
    }
  }
  return extent;
}

TEST(Swords, RunFromThePommelToThePoint) {
  const Extent first = Measure(nanommo::ForgeSword({}));
  EXPECT_FLOAT_EQ(first.lowest, 0.0f);
  EXPECT_FLOAT_EQ(first.highest, 1.0f);
  // The guard is the widest part of the first sword.
  EXPECT_NEAR(first.widest, 0.158f / 2.0f, 0.01f);
}

TEST(Swords, TakeTheShapeTheItemGives) {
  nanommo::items::Sword broad;
  broad.set_width(0.3f);
  broad.set_guard(0.1f);
  const Extent first = Measure(nanommo::ForgeSword({}));
  const Extent wider = Measure(nanommo::ForgeSword(broad));
  EXPECT_GT(wider.widest, first.widest);
  EXPECT_FLOAT_EQ(wider.highest, 1.0f);
}

TEST(Swords, FlasksStandAndBonesHaveKnucklesAtBothEnds) {
  const Extent flask = Measure(nanommo::ForgeFlask({}));
  EXPECT_FLOAT_EQ(flask.lowest, 0.0f);
  EXPECT_FLOAT_EQ(flask.highest, 0.9f);
  EXPECT_NEAR(flask.widest, 0.33f, 0.01f);
  const Extent bone = Measure(nanommo::ForgeBone({}));
  EXPECT_FLOAT_EQ(bone.lowest, 0.0f);
  EXPECT_FLOAT_EQ(bone.highest, 1.0f);
  // The knuckles are wider than the shaft.
  EXPECT_NEAR(bone.widest, 0.05f + 0.065f, 0.01f);
}

TEST(Swords, AnItemIsForgedFromWhatItsLookHas) {
  nanommo::items::Look look;
  EXPECT_FALSE(nanommo::Forged(look));
  EXPECT_TRUE(nanommo::ForgeItem(look).empty());
  look.mutable_flask();
  EXPECT_TRUE(nanommo::Forged(look));
  EXPECT_EQ(nanommo::ForgeItem(look).size(), nanommo::ForgeFlask({}).size());
}

}  // namespace
