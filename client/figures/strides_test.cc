#include "client/figures/strides.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "common/content/content.h"
#include "common/content/rig.h"
#include "server/world/walking.h"

namespace {

constexpr float kFrame = 1.0f / 60.0f;

TEST(KeepingUp, TakesLongerStridesOnLongerLegs) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::rig::Rig& cat = content.monsters.rigs.at("cat");
  const nanommo::rig::Rig small = nanommo::KeepingUp(cat, 0.4f, 1.8f, 3.1f);
  const nanommo::rig::Rig tall = nanommo::KeepingUp(cat, 0.8f, 1.8f, 3.1f);
  EXPECT_LT(small.walk().cycle_ms(), tall.walk().cycle_ms());
  EXPECT_LT(small.run().cycle_ms(), small.walk().cycle_ms());
  EXPECT_GT(small.walk().cycle_ms(), 300u);
  EXPECT_EQ(small.walk().move().keys().rbegin()->at_ms(),
            small.walk().cycle_ms());
}

TEST(KeepingUp, KeepsTheFeetOfEachPetPlanted) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int pets = 0;
  for (const auto& [id, item] : content.items.by_id) {
    const nanommo::items::Pet& pet = item.look().pet();
    if (pet.body().empty()) {
      continue;
    }
    ++pets;
    const auto& body = content.monsters.bodies.at(pet.body());
    const nanommo::rig::Rig rig =
        nanommo::KeepingUp(content.monsters.rigs.at(body.rig()), pet.height(),
                           nanommo::kWalkSpeed, nanommo::kRunSpeed);
    nanommo::Characters looks(rig, body, pet.height(), shader);
    looks.MoveAt(nanommo::kWalkSpeed, nanommo::kRunSpeed);
    for (const auto& [motion, speed] :
         {std::pair{nanommo::protocol::MOTION_WALK, nanommo::kWalkSpeed},
          std::pair{nanommo::protocol::MOTION_RUN, nanommo::kRunSpeed}}) {
      nanommo::Figure owner{.id = 1, .to = motion};
      nanommo::Figure own;
      for (int frame = 0; frame < 240; ++frame) {
        owner.position.z += speed * kFrame;
        nanommo::Heel(own, owner, kFrame);
      }
      ASSERT_EQ(own.to, motion) << item.name();
      for (const nanommo::rig::Leg& leg : nanommo::Legs(rig)) {
        const int foot =
            looks.BoneOf(leg.ball().empty() ? leg.ankle() : leg.ball());
        ASSERT_GE(foot, 0);
        nanommo::Figure steps = own;
        nanommo::Figure ahead = owner;
        float lowest = 10.0f;
        float highest = 0.0f;
        for (int frame = 0; frame < 60; ++frame) {
          ahead.position.z += speed * kFrame;
          nanommo::Heel(steps, ahead, kFrame);
          const float y = looks.BoneAt(steps, foot).at.y;
          lowest = std::min(lowest, y);
          highest = std::max(highest, y);
        }
        EXPECT_GT(highest - lowest, 0.08f * pet.height()) << item.name();
        steps = own;
        ahead = owner;
        Vector3 was = looks.BoneAt(steps, foot).at;
        float slid = 0.0f;
        int planted = 0;
        for (int frame = 0; frame < 60; ++frame) {
          ahead.position.z += speed * kFrame;
          nanommo::Heel(steps, ahead, kFrame);
          const Vector3 at = looks.BoneAt(steps, foot).at;
          if (std::max(at.y, was.y) < lowest + 0.004f) {
            slid += std::fabs(at.z - was.z);
            ++planted;
          }
          was = at;
        }
        ASSERT_GT(planted, 5) << item.name() << " " << leg.ankle();
        EXPECT_LT(slid / (planted * kFrame), 0.2f * speed)
            << item.name() << " " << leg.ankle();
      }
    }
  }
  EXPECT_GE(pets, 3);
}

TEST(StrideRate, FollowsTheSpeedAndThenLengthensTheStride) {
  EXPECT_FLOAT_EQ(nanommo::StrideRate(0.9f, 1.8f), 0.5f);
  EXPECT_FLOAT_EQ(nanommo::StrideRate(1.8f, 1.8f), 1.0f);
  EXPECT_LT(nanommo::StrideRate(6.2f, 3.1f), 1.7f);
  EXPECT_GT(nanommo::StrideRate(6.2f, 3.1f), 1.4f);
}

}  // namespace
