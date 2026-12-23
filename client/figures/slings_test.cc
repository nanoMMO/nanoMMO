#include "client/figures/slings.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/blows.h"
#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "common/content/content.h"

namespace {

using nanommo::Characters;
using nanommo::Figure;
using nanommo::Stow;

constexpr float kFrame = 1.0f / 60.0f;
constexpr uint32_t kSword = 1;
constexpr uint32_t kAshBlade = 6;
constexpr uint32_t kBuckler = 7;
constexpr uint32_t kGreatsword = 23;
constexpr uint32_t kNightCloak = 36;
constexpr uint32_t kPlatedCoat = 40;
constexpr uint32_t kJacket = 50;
constexpr uint32_t kHood = 51;

void Wait(Stow& stow, float seconds) {
  for (float t = 0.0f; t < seconds; t += kFrame) {
    stow.Update(false, false, kFrame);
  }
}

TEST(Stow, PutsAwayWhatRestsAndDrawsItForAnAttack) {
  Stow stow;
  stow.Update(true, false, kFrame);
  Wait(stow, Stow::kRest - 0.1f);
  EXPECT_EQ(stow.share, 0.0f);
  Wait(stow, 0.1f + Stow::kAway + kFrame);
  EXPECT_EQ(stow.share, 1.0f);
  EXPECT_TRUE(stow.hung());

  stow.Update(true, false, kFrame);
  Wait(stow, Stow::kDraw);
  EXPECT_EQ(stow.share, 0.0f);
}

TEST(Stow, StaysOutThroughBlowsAndStaysAwayThroughThem) {
  Stow out;
  Wait(out, Stow::kRest - 0.1f);
  out.Update(false, true, kFrame);
  Wait(out, Stow::kRest - 0.1f);
  EXPECT_EQ(out.share, 0.0f);

  Stow away = nanommo::kStowed;
  away.Update(false, true, kFrame);
  EXPECT_EQ(away.share, 1.0f);
}

TEST(Stow, TurnsBackHalfway) {
  Stow stow;
  Wait(stow, Stow::kRest + 0.3f * Stow::kAway);
  const float before = stow.share;
  ASSERT_GT(before, 0.1f);
  ASSERT_FALSE(stow.hung());
  stow.Update(true, false, kFrame);
  EXPECT_LT(stow.share, before);
  EXPECT_GT(stow.share, 0.0f);
}

TEST(Stow, ChangesOnceEachWay) {
  Stow stow;
  int changes = 0;
  for (float t = 0.0f; t < Stow::kRest + 2.0f; t += kFrame) {
    stow.Update(false, false, kFrame);
    changes += stow.changed ? 1 : 0;
  }
  EXPECT_EQ(changes, 1);
  for (float t = 0.0f; t < 1.0f; t += kFrame) {
    stow.Update(true, false, kFrame);
    changes += stow.changed ? 1 : 0;
  }
  EXPECT_EQ(changes, 2);
}

TEST(Stow, HasTheWeaponInHandBeforeEachSkillsFirstBlow) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (const auto& [id, skill] : content.skills.by_id) {
    if (skill.effect().weapon()) {
      for (const auto& [item_id, item] : content.items.by_id) {
        if (item.has_weapon()) {
          EXPECT_GT(nanommo::BeatsOf(skill, &item.weapon())[0].at, Stow::kDraw)
              << skill.name() << " with " << item.name();
        }
      }
    } else if (skill.effect().damage() > 0) {
      EXPECT_GT(nanommo::BeatsOf(skill, nullptr)[0].at, Stow::kDraw)
          << skill.name();
    }
  }
}

class SlingsTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    content_ = *nanommo::ReadContent(NANOMMO_CONTENT);
    people_ = std::make_unique<Characters>(
        content_.rig, LoadShaderFromMemory(nullptr, nullptr), content_.figures);
    for (const auto& [id, item] : content_.items.by_id) {
      if (item.has_weapon()) {
        people_->Hold(id, item.look(), LoadShaderFromMemory(nullptr, nullptr));
        weapons_[id] = item.name();
      } else if (item.look().parts_size() > 0) {
        people_->Wear(id, item.look(), item.equip().slot());
      }
    }
  }

  static Figure Stowed(uint32_t weapon, std::vector<uint32_t> wearing = {}) {
    Figure figure{.id = 1,
                  .to = nanommo::protocol::MOTION_IDLE,
                  .weapon = weapon,
                  .wearing = std::move(wearing)};
    figure.features.emplace();
    figure.stows.fill(nanommo::kStowed);
    return figure;
  }

  nanommo::Slung OnTheBack(const Figure& figure, int hand = 0) const {
    const auto slung = people_->TorsoOf(figure).slung[hand];
    EXPECT_TRUE(slung.has_value());
    return slung.value_or(nanommo::Slung{});
  }

  nanommo::Content content_;
  std::unique_ptr<Characters> people_;
  std::map<uint32_t, std::string> weapons_;

 private:
  std::unique_ptr<nanommo::Window> window_;
};

float Between(Vector3 a, Vector3 b, Vector3 c, Vector3 d) {
  float nearest = 1e9f;
  for (int i = 0; i <= 40; ++i) {
    for (int j = 0; j <= 10; ++j) {
      nearest =
          std::min(nearest, Vector3Distance(Vector3Lerp(a, b, i / 40.0f),
                                            Vector3Lerp(c, d, j / 10.0f)));
    }
  }
  return nearest;
}

TEST_F(SlingsTest, HangsOneBladeWithItsGripOverTheRightShoulder) {
  for (const uint32_t weapon : {kSword, kGreatsword}) {
    const auto blade = people_->Blade(Stowed(weapon));
    ASSERT_TRUE(blade.has_value());
    const auto& [hilt, tip] = *blade;
    EXPECT_LT(hilt.x, -0.1f) << weapon;
    EXPECT_GT(OnTheBack(Stowed(weapon)).from.y, 1.6f) << weapon;
    EXPECT_GT(tip.x, 0.1f) << weapon;
    EXPECT_LT(tip.y, 1.0f) << weapon;
    EXPECT_LT(std::max(hilt.z, tip.z), -0.05f) << weapon;
  }
}

TEST_F(SlingsTest, CrossesTwoBladesWithoutTouching) {
  const Figure figure = Stowed(kAshBlade, {kSword});
  const nanommo::Slung right = OnTheBack(figure, 0);
  const nanommo::Slung left = OnTheBack(figure, 1);
  EXPECT_LT(right.from.x, -0.1f);
  EXPECT_GT(right.to.x, 0.1f);
  EXPECT_GT(left.from.x, 0.1f);
  EXPECT_LT(left.to.x, -0.1f);
  EXPECT_GT(Between(right.from, right.to, left.from, left.to), 0.015f);
}

TEST_F(SlingsTest, LaysAWeaponOverAShield) {
  const Figure figure = Stowed(kSword, {kBuckler});
  const nanommo::Slung shield = OnTheBack(figure, 1);
  EXPECT_NEAR(shield.from.x, 0.0f, 0.05f);
  EXPECT_LT(shield.from.z, -0.05f);
  EXPECT_LT(OnTheBack(figure).from.z, OnTheBack(Stowed(kSword)).from.z);
}

TEST_F(SlingsTest, KeepsEachWeaponOffEachBuildAndTheGround) {
  for (const auto& [weapon, name] : weapons_) {
    for (int build = 0; build < content_.rig.builds_size(); ++build) {
      for (const auto motion :
           {nanommo::protocol::MOTION_IDLE, nanommo::protocol::MOTION_RUN}) {
        for (const float time : {0.0f, 0.2f, 0.4f, 0.6f}) {
          Figure figure = Stowed(weapon);
          figure.features->build = build;
          figure.to = motion;
          figure.to_time = time;
          const nanommo::Torso torso = people_->TorsoOf(figure);
          ASSERT_TRUE(torso.slung[0].has_value()) << name;
          const nanommo::Slung& slung = *torso.slung[0];
          EXPECT_GT(std::min(slung.from.y, slung.to.y), 0.15f)
              << name << " on build " << build << " at " << time;
          EXPECT_GT(Between(slung.from, slung.to, torso.hips, torso.neck),
                    0.09f)
              << name << " on build " << build << " at " << time;
        }
      }
    }
  }
}

TEST_F(SlingsTest, GoesFartherBackOverACloak) {
  for (const uint32_t weapon : {kSword, kGreatsword}) {
    const nanommo::Slung bare = OnTheBack(Stowed(weapon));
    const nanommo::Slung cloaked = OnTheBack(Stowed(weapon, {kNightCloak}));
    EXPECT_LT(cloaked.from.z, bare.from.z - 0.02f) << weapon;
  }
}

TEST_F(SlingsTest, GoesFartherBackOverAHoodThatIsDown) {
  const nanommo::Slung down = OnTheBack(Stowed(kSword, {kJacket}));
  const nanommo::Slung coat = OnTheBack(Stowed(kSword, {kPlatedCoat}));
  EXPECT_LT(down.from.z, coat.from.z - 0.05f);
}

TEST_F(SlingsTest, TellsHowFarTheShouldersOfAGarmentStandOff) {
  const float jacket = people_->TorsoOf(Stowed(kSword, {kJacket})).shoulder;
  const float coat = people_->TorsoOf(Stowed(kSword, {kPlatedCoat})).shoulder;
  EXPECT_GT(jacket, 0.06f);
  EXPECT_GT(coat, jacket + 0.01f);
  EXPECT_LT(coat, 0.12f);
}

TEST_F(SlingsTest, CarriesEachWeaponThereWithoutAJump) {
  constexpr float kStep = 0.002f;
  for (const auto& [weapon, name] : weapons_) {
    Figure figure = Stowed(weapon);
    figure.stows = {};
    auto last = people_->Blade(figure);
    ASSERT_TRUE(last.has_value()) << name;
    for (float share = kStep; share <= 1.0f; share += kStep) {
      figure.stows[0].share = share;
      const auto blade = people_->Blade(figure);
      EXPECT_LT(Vector3Distance(blade->first, last->first), 0.03f)
          << name << " at " << share;
      EXPECT_LT(Vector3Distance(blade->second, last->second), 0.08f)
          << name << " at " << share;
      last = blade;
    }
  }
}

TEST_F(SlingsTest, HasTheHandOnTheGripAsTheyPart) {
  Figure figure = Stowed(kSword);
  figure.stows[0].share = Stow::kHung - 0.001f;
  const auto before = people_->TorsoOf(figure);
  figure.stows[0].share = Stow::kHung;
  const auto after = people_->TorsoOf(figure);
  ASSERT_TRUE(before.slung[0].has_value());
  ASSERT_TRUE(after.slung[0].has_value());
  EXPECT_LT(Vector3Distance(before.slung[0]->from, after.slung[0]->from),
            0.01f);
}

}  // namespace
