#include "client/scenery/castle/court_trees.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "common/content/castle.h"
#include "common/content/world.h"

namespace {

constexpr unsigned char kBark = 253;
constexpr unsigned char kLeafy = 252;

class CourtTrees : public testing::Test {
 protected:
  void SetUp() override {
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    for (int land = 0; land < world.lands_size(); ++land) {
      if (world.lands(land).has_castle()) {
        own_ = nanommo::LandOf(world, land);
      }
    }
    ASSERT_TRUE(own_.has_castle());
    for (const nanommo::CastleFitting& fitting :
         nanommo::PlanOf(own_.castle()).fittings) {
      if (fitting.kind == nanommo::castle::Fitting::TREE) {
        fittings_.push_back(fitting);
      }
    }
    ASSERT_FALSE(fittings_.empty());
    trees_ = nanommo::CourtTrees(own_, {}, WHITE);
    ASSERT_EQ(trees_.size(), fittings_.size());
  }

  nanommo::world::Land own_;
  std::vector<nanommo::CastleFitting> fittings_;
  std::vector<nanommo::Raised> trees_;
};

TEST_F(CourtTrees, HaveTheBarkAndTheLeavesOfWildTrees) {
  for (const nanommo::Raised& tree : trees_) {
    int bark = 0;
    int leaves = 0;
    for (const nanommo::Face& face : tree.parts.solid) {
      if (face.color.a == kBark) {
        ++bark;
        EXPECT_GE(face.grain[0].x, 65.0f);
      } else {
        ASSERT_EQ(face.color.a, kLeafy);
        ++leaves;
      }
    }
    EXPECT_GT(bark, 0);
    EXPECT_GT(leaves, 200);
  }
}

TEST_F(CourtTrees, LeaveRoomToWalkUnderTheirLeaves) {
  for (std::size_t k = 0; k < trees_.size(); ++k) {
    float lowest = 1e9f;
    for (const nanommo::Face& face : trees_[k].parts.solid) {
      if (face.color.a == kLeafy) {
        lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
      }
    }
    EXPECT_GE(lowest, fittings_[k].y + nanommo::kCourtClear);
  }
}

TEST_F(CourtTrees, KeepTheirRootsInsideTheirRing) {
  for (std::size_t k = 0; k < trees_.size(); ++k) {
    const nanommo::CastleFitting& fitting = fittings_[k];
    const float soil = fitting.y + nanommo::TreeRing::kSoil;
    float reach = 0.0f;
    for (const nanommo::Face& face : trees_[k].parts.solid) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        if (at.y > soil && at.y < soil + 1.0f) {
          reach =
              std::max(reach, std::hypot(at.x - fitting.x, at.z - fitting.z));
        }
      }
    }
    EXPECT_GT(reach, trees_[k].parts.girth);
    EXPECT_LT(reach, fitting.width / 2.0f - nanommo::TreeRing::kThickness);
  }
}

TEST_F(CourtTrees, TakeTheTintOfTheLand) {
  const std::vector<nanommo::Raised> dark =
      nanommo::CourtTrees(own_, {}, {128, 128, 128, 255});
  const nanommo::Face& light_leaf = trees_[0].parts.solid.back();
  const nanommo::Face& dark_leaf = dark[0].parts.solid.back();
  EXPECT_LT(dark_leaf.color.g, light_leaf.color.g);
  EXPECT_EQ(dark_leaf.color.a, light_leaf.color.a);
}

TEST(CourtTreesOfALand, AreNoneWithoutACastle) {
  EXPECT_TRUE(nanommo::CourtTrees(nanommo::world::Land(), {}, WHITE).empty());
}

}  // namespace
