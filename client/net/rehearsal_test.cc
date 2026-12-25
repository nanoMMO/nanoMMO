#include "client/net/rehearsal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "absl/status/status.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/terrain.h"

namespace {
namespace protocol = nanommo::protocol;
using nanommo::Rehearsal;

constexpr float kFrame = 1.0f / 60.0f;
constexpr uint32_t kSkeleton = 1;

protocol::World Shown(const Rehearsal& rehearsal) {
  protocol::World world;
  rehearsal.Show(world);
  return world;
}

TEST(Rehearsal, CastsEachDesignedSkillAtACreatureCloseBy) {
  constexpr float kNear = 3.5f;
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  Rehearsal rehearsal(content, nanommo::Terrain(), 0);
  uint32_t casts = 0;
  for (const auto& [id, skill] : content.skills.designs) {
    ASSERT_EQ(rehearsal.Begin({}, kSkeleton, protocol::MOTION_SKILL, id, kNear),
              absl::OkStatus());
    rehearsal.Step(kFrame, false);
    const protocol::World world = Shown(rehearsal);
    EXPECT_EQ(world.players(0).motion(), protocol::MOTION_SKILL);
    EXPECT_EQ(world.players(0).skill(), id);
    EXPECT_EQ(world.players(0).casts(), ++casts);
    const protocol::Monster& target = world.monsters(0);
    EXPECT_NEAR(std::hypot(nanommo::Metres(target.x_cm()),
                           nanommo::Metres(target.z_cm())),
                std::min(0.8f * skill.effect().reach(), kNear), 0.02f);
    for (float time = 0.0f; time < 10.0f && !rehearsal.done(); time += kFrame) {
      rehearsal.Step(kFrame, false);
    }
    EXPECT_TRUE(rehearsal.done()) << id;
    EXPECT_TRUE(std::ranges::any_of(rehearsal.TakeEvents(), [](const auto&
                                                                   event) {
      return event.kind() == protocol::EVENT_HIT && event.amount() > 0;
    })) << id;
  }
}

}  // namespace
