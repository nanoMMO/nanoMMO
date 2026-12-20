#include "client/figures/weapons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "client/figures/swords.h"
#include "client/render/triangles.h"
#include "common/content/items.pb.h"

namespace {

struct Extent {
  float lowest = 1e9f;
  float highest = -1e9f;
  float left = 0.0f;
  float right = 0.0f;
  float deepest = 0.0f;
};

Extent Measure(const std::vector<nanommo::Face>& faces) {
  Extent extent;
  for (const nanommo::Face& face : faces) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      EXPECT_TRUE(std::isfinite(at.x) && std::isfinite(at.y) &&
                  std::isfinite(at.z));
      extent.lowest = std::min(extent.lowest, at.y);
      extent.highest = std::max(extent.highest, at.y);
      extent.left = std::min(extent.left, at.x);
      extent.right = std::max(extent.right, at.x);
      extent.deepest = std::max(extent.deepest, std::abs(at.z));
    }
  }
  return extent;
}

TEST(Weapons, PolearmsRunFromTheButtToTheHeadsPoint) {
  for (const auto head :
       {nanommo::items::Polearm::HEAD_LEAF, nanommo::items::Polearm::HEAD_BROAD,
        nanommo::items::Polearm::HEAD_SPIKE,
        nanommo::items::Polearm::HEAD_HALBERD,
        nanommo::items::Polearm::HEAD_GLAIVE}) {
    nanommo::items::Polearm polearm;
    polearm.set_head(head);
    polearm.set_tassel(0.2f);
    const Extent spear = Measure(nanommo::ForgePolearm(polearm, 2.2f));
    EXPECT_NEAR(spear.lowest, 0.0f, 1e-4f) << head;
    EXPECT_NEAR(spear.highest, 2.2f, 1e-4f) << head;
  }
}

TEST(Weapons, AHalberdsBladeStandsOutOnOneSideAndItsHookOnTheOther) {
  nanommo::items::Polearm halberd;
  halberd.set_head(nanommo::items::Polearm::HEAD_HALBERD);
  halberd.set_head_width(0.3f);
  const Extent extent = Measure(nanommo::ForgePolearm(halberd, 2.4f));
  EXPECT_NEAR(extent.right, 0.3f, 0.01f);
  EXPECT_NEAR(extent.left, -0.15f, 0.01f);
  // A leaf is as wide either way, and narrower.
  const Extent leaf = Measure(nanommo::ForgePolearm({}, 2.4f));
  EXPECT_NEAR(leaf.right, -leaf.left, 1e-4f);
  EXPECT_LT(leaf.right, extent.right);
}

TEST(Weapons, AnAxesEdgeIsOutAlongXAndASecondBladeMirrorsIt) {
  nanommo::items::Axe axe;
  axe.set_reach(0.2f);
  axe.set_curve(0.0f);
  const Extent one = Measure(nanommo::ForgeAxe(axe, 1.0f));
  EXPECT_NEAR(one.right, 0.2f, 1e-4f);
  EXPECT_GT(one.left, -0.06f);
  EXPECT_NEAR(one.lowest, 0.0f, 1e-4f);
  axe.set_blades(2);
  const Extent two = Measure(nanommo::ForgeAxe(axe, 1.0f));
  EXPECT_NEAR(two.left, -0.2f, 1e-4f);
}

TEST(Weapons, MacesEndInTheirHeadsAtTheirLength) {
  for (const auto head :
       {nanommo::items::Mace::HEAD_BLOCK, nanommo::items::Mace::HEAD_FLANGED,
        nanommo::items::Mace::HEAD_SPIKED}) {
    for (const uint32_t points : {0u, 1u, 3u, 20u}) {
      nanommo::items::Mace mace;
      mace.set_head(head);
      mace.set_points(points);
      const Extent extent = Measure(nanommo::ForgeMace(mace, 1.0f));
      EXPECT_NEAR(extent.lowest, 0.0f, 1e-4f);
      EXPECT_NEAR(extent.highest, 1.0f, 0.01f) << head << " " << points;
    }
  }
  // A block's faces are as far out as half its size.
  nanommo::items::Mace hammer;
  hammer.set_size(0.3f);
  EXPECT_NEAR(Measure(nanommo::ForgeMace(hammer, 1.0f)).right, 0.15f, 1e-4f);
}

TEST(Weapons, AStaffsGemIsAtItsTopAndGlows) {
  for (const auto gem :
       {nanommo::items::Staff::GEM_ORB, nanommo::items::Staff::GEM_CRYSTAL}) {
    for (const uint32_t strands : {1u, 3u}) {
      nanommo::items::Staff staff;
      staff.set_gem(gem);
      staff.set_strands(strands);
      staff.set_twist(2.0f);
      const Extent body = Measure(nanommo::ForgeStaff(staff, 1.8f));
      const Extent jewel = Measure(nanommo::ForgeGem(staff, 1.8f));
      // The strands' rings lean as they twist, a millimetre past the foot.
      EXPECT_NEAR(body.lowest, 0.0f, 0.003f);
      EXPECT_LT(body.highest, 1.8f);
      EXPECT_NEAR(jewel.highest, 1.8f, 1e-4f);
      EXPECT_GT(jewel.lowest, 1.5f);
    }
  }
  nanommo::items::Look look;
  look.mutable_staff()->set_glow(2.0f);
  look.set_length(1.8f);
  EXPECT_FLOAT_EQ(nanommo::GlowOf(look), 2.0f);
  EXPECT_FALSE(nanommo::ForgeGlow(look).empty());
  // The rest of the staff is forged without its gem.
  EXPECT_EQ(nanommo::ForgeItem(look).size(),
            nanommo::ForgeStaff(look.staff(), 1.8f).size());
  // A sword glows with nothing.
  look.mutable_sword();
  EXPECT_FLOAT_EQ(nanommo::GlowOf(look), 0.0f);
}

TEST(Weapons, AGlowingEdgeIsForgedApartFromTheRest) {
  nanommo::items::Look look;
  look.set_length(0.9f);
  look.mutable_mace()->set_head(nanommo::items::Mace::HEAD_SPIKED);
  const std::size_t whole = nanommo::ForgeItem(look).size();
  EXPECT_TRUE(nanommo::ForgeGlow(look).empty());
  look.mutable_mace()->set_glow(1.4f);
  const std::size_t glowing = nanommo::ForgeGlow(look).size();
  // The spikes' points glow, and the ball and the haft don't.
  EXPECT_GT(glowing, 0U);
  EXPECT_EQ(nanommo::ForgeItem(look).size() + glowing, whole);
  EXPECT_FLOAT_EQ(nanommo::GlowOf(look), 1.4f);
  // A polearm, an axe and a sword glow along their edges as well.
  nanommo::items::Look polearm;
  polearm.set_length(2.0f);
  polearm.mutable_polearm()->set_glow(1.0f);
  EXPECT_FALSE(nanommo::ForgeGlow(polearm).empty());
  nanommo::items::Look axe;
  axe.set_length(0.9f);
  axe.mutable_axe()->set_glow(1.0f);
  EXPECT_FALSE(nanommo::ForgeGlow(axe).empty());
  nanommo::items::Look sword;
  sword.mutable_sword()->set_glow(1.0f);
  EXPECT_FALSE(nanommo::ForgeGlow(sword).empty());
}

TEST(Weapons, ACurvedSwordBowsBackWithItsPointStillAtTheTop) {
  nanommo::items::Sword sabre;
  sabre.set_curve(0.2f);
  const Extent curved = Measure(nanommo::ForgeSword(sabre));
  const Extent straight = Measure(nanommo::ForgeSword({}));
  EXPECT_FLOAT_EQ(curved.highest, 1.0f);
  EXPECT_LT(curved.left, straight.left - 0.04f);
  EXPECT_NEAR(curved.right, straight.right, 1e-4f);
}

}  // namespace
