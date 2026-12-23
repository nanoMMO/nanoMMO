#include "client/figures/swords.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

#include "client/figures/crystals.h"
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

nanommo::items::Sword Crystal() {
  nanommo::items::Sword sword;
  sword.mutable_crystal();
  return sword;
}

float WidestAbove(const std::vector<nanommo::Face>& faces, float from) {
  float widest = 0.0f;
  for (const nanommo::Face& face : faces) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      widest = std::max(widest, at.y > from ? std::abs(at.x) : 0.0f);
    }
  }
  return widest;
}

TEST(Swords, ACrystalOneIsSlenderFromItsPommelToItsPoint) {
  for (const uint32_t seed : {0u, 1u, 2u, 3u}) {
    for (const float uneven : {0.0f, 0.5f, 1.0f}) {
      nanommo::items::Sword sword = Crystal();
      sword.set_width(0.05f);
      sword.mutable_crystal()->set_seed(seed);
      sword.mutable_crystal()->set_uneven(uneven);
      const std::vector<nanommo::Face> faces = nanommo::ForgeSword(sword);
      const Extent extent = Measure(faces);
      EXPECT_NEAR(extent.lowest, 0.0f, 1e-5f);
      EXPECT_NEAR(extent.highest, 1.0f, 1e-5f);
      EXPECT_LT(WidestAbove(faces, 0.65f), 0.035f);
      EXPECT_GT(WidestAbove(faces, 0.65f), 0.012f);
    }
  }
}

TEST(Swords, ACrystalOneIsClosedWithItsFacesOutward) {
  for (uint32_t seed = 0; seed < 32; ++seed) {
    for (const float uneven : {0.0f, 0.5f, 1.0f}) {
      nanommo::items::Sword sword = Crystal();
      sword.mutable_crystal()->set_seed(seed);
      sword.mutable_crystal()->set_uneven(uneven);
      Vector3 sum{0.0f, 0.0f, 0.0f};
      float area = 0.0f;
      float volume = 0.0f;
      for (const nanommo::Face& face : nanommo::ForgeSword(sword)) {
        const Vector3 normal = Vector3CrossProduct(
            Vector3Subtract(face.b, face.a), Vector3Subtract(face.c, face.a));
        sum = Vector3Add(sum, normal);
        area += Vector3Length(normal);
        volume += Vector3DotProduct(face.a, normal);
      }
      EXPECT_LT(Vector3Length(sum) / area, 1e-5f) << seed << " " << uneven;
      EXPECT_GT(volume, 0.0f);
    }
  }
}

TEST(Swords, ACrystalOneTakesItsShapeFromItsSeed) {
  nanommo::items::Sword sword = Crystal();
  const auto same = [](const std::vector<nanommo::Face>& a,
                       const std::vector<nanommo::Face>& b) {
    return std::ranges::equal(
        a, b, [](const nanommo::Face& x, const nanommo::Face& y) {
          return x.a.x == y.a.x && x.a.y == y.a.y && x.a.z == y.a.z;
        });
  };
  const std::vector<nanommo::Face> first = nanommo::ForgeSword(sword);
  EXPECT_TRUE(same(first, nanommo::ForgeSword(sword)));
  sword.mutable_crystal()->set_seed(1);
  EXPECT_FALSE(same(first, nanommo::ForgeSword(sword)));
}

TEST(Swords, ACrystalOneHasTheShardsAndRootsItAsksFor) {
  nanommo::items::Sword bare = Crystal();
  bare.mutable_crystal()->set_shards(0);
  bare.mutable_crystal()->set_roots(0);
  nanommo::items::Sword shards = bare;
  shards.mutable_crystal()->set_shards(5);
  nanommo::items::Sword roots = bare;
  roots.mutable_crystal()->set_roots(3);
  const std::size_t least = nanommo::ForgeSword(bare).size();
  EXPECT_GT(nanommo::ForgeSword(shards).size(), least);
  EXPECT_GT(nanommo::ForgeSword(roots).size(), least);
}

TEST(Swords, OnlyTheCoreOfACrystalOneGlows) {
  nanommo::items::Look look;
  *look.mutable_sword() = Crystal();
  look.mutable_sword()->set_edge(0x123456FF);
  const std::size_t whole = nanommo::ForgeItem(look).size();
  look.mutable_sword()->set_glow(1.0f);
  const std::vector<nanommo::Face> core = nanommo::ForgeGlow(look);
  EXPECT_GT(core.size(), 0U);
  EXPECT_EQ(nanommo::ForgeItem(look).size() + core.size(), whole);
  EXPECT_LT(Measure(core).widest, 0.02f);
  for (const nanommo::Face& face : core) {
    EXPECT_EQ(ColorToInt(face.color), 0x123456FF);
  }
}

TEST(Swords, ACrystalOneIsThickerInItsPicture) {
  const std::vector<nanommo::Face> held = nanommo::ForgeSword(Crystal());
  const std::vector<nanommo::Face> pictured =
      nanommo::GrowSwordForPicture(Crystal());
  EXPECT_NEAR(Measure(pictured).highest, 1.0f, 1e-5f);
  EXPECT_GT(WidestAbove(pictured, 0.65f), 1.5f * WidestAbove(held, 0.65f));
}

TEST(Swords, FlasksStandAndBonesHaveKnucklesAtBothEnds) {
  const Extent flask = Measure(nanommo::ForgeFlask({}));
  EXPECT_FLOAT_EQ(flask.lowest, 0.0f);
  EXPECT_FLOAT_EQ(flask.highest, 0.9f);
  EXPECT_NEAR(flask.widest, 0.33f, 0.01f);
  const Extent bone = Measure(nanommo::ForgeBone({}));
  EXPECT_FLOAT_EQ(bone.lowest, 0.0f);
  EXPECT_FLOAT_EQ(bone.highest, 1.0f);
  EXPECT_NEAR(bone.widest, 0.05f + 0.065f, 0.01f);
}

TEST(Swords, AFishIsAsTallAsItsDepthAndAnEelBends) {
  nanommo::items::Fish herring;
  herring.set_depth(0.34f);
  const Extent straight = Measure(nanommo::ForgeFish(herring));
  EXPECT_NEAR(straight.highest - straight.lowest, 1.0f, 0.05f);
  nanommo::items::Fish eel = herring;
  eel.set_depth(0.12f);
  eel.set_winds(0.42f);
  const std::vector<nanommo::Face> bent = nanommo::ForgeFish(eel);
  EXPECT_FALSE(bent.empty());
  EXPECT_GT(Measure(bent).widest, 0.2f);
}

TEST(Swords, ARodHasItsLineInItsPictureAlone) {
  const nanommo::items::Pole pole;
  const std::vector<nanommo::Face> rod = nanommo::ForgePole(pole);
  const std::vector<nanommo::Face> pictured = nanommo::ForgeRodAndLine(pole);
  EXPECT_GT(pictured.size(), rod.size());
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
