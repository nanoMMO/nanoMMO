#include "client/figures/fx.h"

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/platform/window.h"
#include "client/scenery/tread.h"
#include "common/content/skills.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Figure;
using nanommo::Fx;

class FxTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
  }

  static std::unique_ptr<Fx> Of(std::string_view text) {
    const absl::StatusOr<nanommo::SkillTable> skills =
        nanommo::ParseSkills(text);
    EXPECT_TRUE(skills.ok()) << skills.status();
    return std::make_unique<Fx>(*skills);
  }

  static Figure Casting(uint32_t id, float time) {
    return {.id = id,
            .to = nanommo::protocol::MOTION_SKILL,
            .to_skill = 1,
            .to_time = time};
  }

 private:
  std::unique_ptr<nanommo::Window> window_;
};

TEST_F(FxTest, LastUntilTheSkillsFxAreOver) {
  const std::unique_ptr<Fx> fx = Of(R"pb(
    skills {
      id: 1
      name: "Glow"
      level: 1
      effect { cast_ms: 500 }
      look { fx { kind: GLOW from_ms: 200 for_ms: 800 size: 1 } }
    }
  )pb");
  Figure player = Casting(1, 0.0f);

  fx->Update({player}, 0.0f);
  EXPECT_EQ(fx->casts(), 1u);

  player.to = nanommo::protocol::MOTION_IDLE;
  player.to_skill = 0;
  fx->Update({player}, 0.6f);
  EXPECT_EQ(fx->casts(), 1u);
  fx->Update({player}, 0.6f);
  EXPECT_EQ(fx->casts(), 0u);
}

constexpr std::string_view kNova = R"pb(
  skills {
    id: 1
    name: "Nova"
    level: 1
    effect { cast_ms: 500 }
    look {
      fx { kind: RING from_ms: 200 for_ms: 300 size: 4 }
      art { kind: SHOCK from_ms: 200 for_ms: 300 size: 4 }
      art { kind: SNOWFLAKE from_ms: 200 for_ms: 500 stay_ms: 900 size: 3 }
      art { kind: LIGHT from_ms: 200 for_ms: 100 stay_ms: 900 size: 6 }
    }
  }
)pb";

TEST_F(FxTest, TellsOfABlowOnTheFrameItLands) {
  const std::unique_ptr<Fx> fx = Of(R"pb(
    skills {
      id: 1
      name: "Kick"
      level: 1
      effect { damage: 9 reach: 2 cast_ms: 900 hit_ms: 300 }
      look { fx { kind: GLOW for_ms: 800 size: 1 } }
    }
  )pb");
  const Figure wolf = {
      .id = 7, .monster = true, .position = {0.0f, 0.0f, 1.0f}};
  const auto update = [&](float time, float seconds) {
    Figure player = Casting(1, time);
    player.target = 7;
    fx->Update({player, wolf}, seconds);
  };
  update(0.0f, 0.0f);
  update(0.29f, 0.29f);
  EXPECT_TRUE(fx->TakeContacts().empty());

  update(0.31f, 0.02f);

  const std::vector<nanommo::Contact> contacts = fx->TakeContacts();
  ASSERT_EQ(contacts.size(), 1u);
  EXPECT_EQ(contacts[0].struck, std::vector<uint32_t>{7});
  EXPECT_TRUE(fx->TakeContacts().empty());
}

TEST_F(FxTest, StaysForAsLongAsItsArtDoes) {
  const std::unique_ptr<Fx> fx = Of(kNova);
  fx->Update({Casting(1, 0.0f)}, 0.0f);
  fx->Update({}, 1.5f);
  EXPECT_EQ(fx->casts(), 1u);
  fx->Update({}, 0.2f);
  EXPECT_EQ(fx->casts(), 0u);
}

TEST_F(FxTest, SendsAWaveOutOnceWhenItSetsOff) {
  const std::unique_ptr<Fx> fx = Of(kNova);
  Figure player = Casting(1, 0.1f);
  player.position = {3.0f, 0.0f, 5.0f};
  fx->Update({player}, 0.0f);
  EXPECT_TRUE(fx->TakeShocks().empty());

  player.to_time = 0.25f;
  fx->Update({player}, 0.15f);
  const std::vector<Fx::Shock> shocks = fx->TakeShocks();
  ASSERT_EQ(shocks.size(), 1u);
  EXPECT_EQ(shocks[0].at.x, 3.0f);
  EXPECT_EQ(shocks[0].reach, 4.0f);

  player.to_time = 0.3f;
  fx->Update({player}, 0.05f);
  EXPECT_TRUE(fx->TakeShocks().empty());
}

TEST_F(FxTest, PressesTheGrassUnderWhatLiesOnIt) {
  const std::unique_ptr<Fx> fx = Of(kNova);
  std::vector<nanommo::Foot> feet;
  fx->Update({Casting(1, 0.1f)}, 0.0f);
  fx->Press(feet);
  EXPECT_TRUE(feet.empty());

  fx->Update({Casting(1, 0.6f)}, 0.5f);
  fx->Press(feet);
  ASSERT_EQ(feet.size(), 1u);
  EXPECT_FLOAT_EQ(feet[0].radius, 3.0f);
  EXPECT_FLOAT_EQ(feet[0].weight, 1.0f);
}

constexpr std::string_view kBomb = R"pb(
  skills {
    id: 1
    name: "Bomb"
    level: 1
    effect {
      cast_ms: 900
      damage: 9
      reach: 9
      blast: 3
      blows { at_ms: 200 }
    }
    look {
      fx { kind: SHAKE at: TARGET from_ms: 200 for_ms: 300 size: 1 }
      art {
        kind: FLASH
        from_ms: 200
        for_ms: 60
        color: 0xFFF1CFFF
        shades: [ 0x3A0C12FF ]
      }
      art { kind: LIGHT at: TARGET from_ms: 200 for_ms: 500 size: 6 }
    }
  }
)pb";

TEST_F(FxTest, FlashesForTheCasterAlone) {
  const std::unique_ptr<Fx> fx = Of(kBomb);
  Figure player = Casting(1, 0.21f);

  fx->Update({player}, 0.0f);
  EXPECT_FALSE(fx->Flash().has_value());

  player.you = true;
  fx->Update({player}, 0.0f);
  ASSERT_TRUE(fx->Flash().has_value());
  EXPECT_EQ(ColorToInt(fx->Flash()->dark), ColorToInt(GetColor(0x3A0C12FF)));

  player.to_time = 0.27f;
  fx->Update({player}, 0.06f);
  EXPECT_FALSE(fx->Flash().has_value());
}

TEST_F(FxTest, KeepsABlastWhereItsFirstBlowWas) {
  const std::unique_ptr<Fx> fx = Of(kBomb);
  Figure player = Casting(1, 0.1f);
  player.target = 7;
  Figure wolf = {.id = 7, .monster = true, .position = {4.0f, 0.0f, 0.0f}};
  fx->Update({player, wolf}, 0.0f);
  player.to_time = 0.3f;
  fx->Update({player, wolf}, 0.2f);

  wolf.position.x = 8.0f;
  player.to_time = 0.4f;
  fx->Update({player, wolf}, 0.1f);

  std::vector<nanommo::PointLight> lights;
  fx->Lights({}, nanommo::Terrain(), lights);
  ASSERT_EQ(lights.size(), 1u);
  EXPECT_EQ(lights[0].at.x, 4.0f);
}

TEST_F(FxTest, ShakesTheCameraOfTheCasterAlone) {
  const std::unique_ptr<Fx> fx = Of(kBomb);
  Figure caster = Casting(1, 0.21f);
  fx->Update({caster}, 0.0f);
  EXPECT_EQ(Vector3Length(fx->Shake()), 0.0f);

  caster.you = true;
  fx->Update({caster}, 0.0f);
  const float alone = Vector3Length(fx->Shake());
  EXPECT_GT(alone, 0.0f);
  EXPECT_LT(alone, 0.2f);

  fx->Update({caster, Casting(2, 0.21f), Casting(3, 0.21f)}, 0.0f);
  EXPECT_FLOAT_EQ(Vector3Length(fx->Shake()), alone);
}

TEST_F(FxTest, LightsTheGroundByAFewOfTheCastsInACrowd) {
  const std::unique_ptr<Fx> fx = Of(kNova);
  const nanommo::Terrain terrain;
  const Camera3D camera{.target = {0.0f, 0.0f, 0.0f}};
  std::vector<Figure> crowd = {Casting(1, 0.35f), Casting(2, 0.35f)};
  fx->Update(crowd, 0.0f);
  std::vector<nanommo::PointLight> two;
  fx->Lights(camera, terrain, two);
  EXPECT_EQ(two.size(), 2u);

  for (uint32_t id = 3; id < 40; ++id) {
    crowd.push_back(Casting(id, 0.35f));
    crowd.back().position.x = 0.1f * static_cast<float>(id);
  }
  fx->Update(crowd, 0.0f);
  std::vector<nanommo::PointLight> few;
  fx->Lights(camera, terrain, few);
  ASSERT_EQ(few.size(), 4u);
  for (const nanommo::PointLight& light : few) {
    EXPECT_LT(light.at.x, 0.45f);
  }
}

}  // namespace
