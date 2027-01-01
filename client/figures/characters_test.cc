#include "client/figures/characters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::Content GamesContent() {
  return *nanommo::ReadContent(NANOMMO_CONTENT);
}

struct Fighter {
  Fighter(const nanommo::Content& content, uint32_t id, Shader shader)
      : kind(content.monsters.kinds.at(id)),
        swing(content.skills.by_id.at(kind.look().swing())),
        looks(content.rig, content.monsters.bodies.at(kind.look().body()),
              kind.look().height(), shader) {
    const nanommo::items::Item& held =
        content.items.by_id.at(kind.look().holds());
    looks.Arm(held.id(), held.look());
    looks.SwingWith(swing, kind.fight(), held.weapon());
  }

  nanommo::Figure Swings(int count, float ms, Vector3 aim) const {
    return {
        .id = 7,
        .monster = true,
        .from = nanommo::protocol::MOTION_ATTACK,
        .to = nanommo::protocol::MOTION_ATTACK,
        .to_time = (static_cast<float>(count * kind.fight().swing_ms()) + ms) /
                   1000.0f,
        .aim = aim};
  }

  nanommo::Figure Casts(int cast, float ms, Vector3 aim) const {
    return {.id = 7,
            .monster = true,
            .from = nanommo::protocol::MOTION_IDLE,
            .to = nanommo::protocol::MOTION_SKILL,
            .to_skill = static_cast<uint32_t>(cast) + 1,
            .to_time = ms / 1000.0f,
            .aim = aim};
  }

  nanommo::monsters::Kind kind;
  nanommo::skills::Skill swing;
  nanommo::Characters looks;
};

constexpr std::array<uint32_t, 5> kSwordsmen = {1, 2, 3, 4, 26};

float Misses(const std::pair<Vector3, Vector3>& blade, Vector3 target) {
  constexpr float kTall = 1.8f;
  float misses = std::numeric_limits<float>::max();
  for (int i = 0; i <= 100; ++i) {
    const Vector3 at = Vector3Lerp(blade.first, blade.second, 0.01f * i);
    const float over = std::max(at.y - kTall, 0.0f);
    misses =
        std::min(misses, std::hypot(at.x - target.x, over, at.z - target.z));
  }
  return misses;
}

}  // namespace

TEST(Characters, BuildsAPersonForEachOfTheRigsBuilds) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();

  const nanommo::Characters people(content.rig, shader, content.figures);

  EXPECT_EQ(people.size(), static_cast<std::size_t>(content.rig.builds_size()));
  for (const nanommo::protocol::Motion motion :
       {nanommo::protocol::MOTION_WALK, nanommo::protocol::MOTION_BACK}) {
    const std::optional<nanommo::Gait> gait =
        people.GaitOf({.id = 1, .to = motion, .to_time = 0.5f});
    ASSERT_TRUE(gait.has_value());
    EXPECT_NEAR(std::fabs(gait->footfalls[1] - gait->footfalls[0]), 0.5f,
                0.05f);
  }
}

TEST(Characters, BuildsTheSkeletonOnTheRigWithItsWalk) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();

  const nanommo::Characters monsters(
      content.rig, content.monsters.bodies.at("skeleton"), 1.6f, shader);

  EXPECT_EQ(monsters.size(), 1u);
  const std::optional<nanommo::Gait> gait = monsters.GaitOf(
      {.id = 1, .to = nanommo::protocol::MOTION_WALK, .to_time = 0.5f});
  ASSERT_TRUE(gait.has_value());
  EXPECT_NEAR(std::fabs(gait->footfalls[1] - gait->footfalls[0]), 0.5f, 0.05f);
}

TEST(Characters, BringsTheSwordAcrossTheFrontAsItsArmComesUp) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  constexpr uint32_t kSword = 1;
  nanommo::Characters people(content.rig, shader, content.figures);
  people.Hold(kSword, content.items.by_id.at(kSword).look());

  for (const auto& [motion, gait] :
       {std::pair{nanommo::protocol::MOTION_WALK, &content.rig.walk()},
        std::pair{nanommo::protocol::MOTION_RUN, &content.rig.run()}}) {
    // Facing +z, with the right side at -x. The arm is in front as the cycle
    // starts, and behind half of it later.
    const auto blade = [&](float share) {
      return people
          .Blade({.id = 1,
                  .weapon = kSword,
                  .to = motion,
                  .to_time =
                      share * 0.001f * static_cast<float>(gait->cycle_ms())})
          .value();
    };
    const auto [grip, tip] = blade(0.0f);
    EXPECT_LT(grip.x, 0.0f) << motion;
    EXPECT_GT(tip.x, grip.x + 0.3f) << motion;
    EXPECT_GT(tip.z, grip.z + 0.3f) << motion;
    EXPECT_LT(tip.y, grip.y + 0.3f) << motion;
    EXPECT_LT(blade(0.5f).first.x, grip.x) << motion;
  }
}

TEST(Characters, TurnsTheRightHandForASwordAndRestsAnEmptyOne) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  nanommo::Characters people(content.rig, shader, content.figures);
  const auto sword =
      std::ranges::find_if(content.items.by_id, [](const auto& entry) {
        return entry.second.equip().slot() == nanommo::items::SLOT_MAIN_HAND &&
               entry.second.look().has_sword();
      });
  ASSERT_NE(sword, content.items.by_id.end());
  people.Hold(sword->first, sword->second.look());
  const auto bend = [&](const nanommo::Figure& figure) {
    const Quaternion hand =
        people.BoneAt(figure, people.BoneOf("RightHand")).turn;
    const Quaternion arm =
        people.BoneAt(figure, people.BoneOf("RightForeArm")).turn;
    const Quaternion between = QuaternionMultiply(QuaternionInvert(arm), hand);
    return 2.0f * std::acos(std::min(std::abs(between.w), 1.0f)) * RAD2DEG;
  };
  nanommo::Figure figure{.id = 1};
  for (const nanommo::protocol::Motion motion :
       {nanommo::protocol::MOTION_IDLE, nanommo::protocol::MOTION_WALK,
        nanommo::protocol::MOTION_RUN}) {
    figure.from = figure.to = motion;
    figure.weapon = 0;
    EXPECT_LT(bend(figure), 1.0f) << motion;
    figure.weapon = sword->first;
    const float bent = bend(figure);
    EXPECT_EQ(bent > 30.0f, motion != nanommo::protocol::MOTION_IDLE) << bent;
  }
  figure.stows[0].share = 1.0f;
  EXPECT_LT(bend(figure), 1.0f);
}

TEST(Characters, HoldsATwoHandedWeaponWithBothHands) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  nanommo::Characters people(content.rig, shader, content.figures);
  constexpr uint32_t kShield = 7;
  people.Hold(kShield, content.items.by_id.at(kShield).look());
  for (const auto& [id, skill] : content.skills.by_id) {
    people.Learn(id, skill.look());
  }
  const auto off = [&](const nanommo::Figure& figure, const char* hand) {
    const auto [foot, tip] = people.Blade(figure).value();
    const Vector3 along = Vector3Normalize(Vector3Subtract(tip, foot));
    const Vector3 to =
        Vector3Subtract(people.BoneAt(figure, people.BoneOf(hand)).at, foot);
    return Vector3Length(
        Vector3Subtract(to, Vector3Scale(along, Vector3DotProduct(to, along))));
  };
  constexpr float kPalm = 0.12f;
  constexpr uint32_t kStrike = 5;
  constexpr uint32_t kMines = 43;
  int both = 0;
  for (const auto& [id, item] : content.items.by_id) {
    if (!item.look().has_second_grip()) {
      continue;
    }
    both += item.equip().two_handed() ? 1 : 0;
    people.Hold(id, item.look());
    nanommo::Figure figure{.id = 1, .weapon = id};
    figure.stows.fill({.rest = 3.0f, .share = 0.0f});
    for (const nanommo::protocol::Motion motion :
         {nanommo::protocol::MOTION_IDLE, nanommo::protocol::MOTION_WALK,
          nanommo::protocol::MOTION_RUN, nanommo::protocol::MOTION_SKILL}) {
      figure.from = figure.to = motion;
      figure.from_skill = figure.to_skill =
          motion != nanommo::protocol::MOTION_SKILL ? 0
          : item.has_tool()                         ? kMines
                                                    : kStrike;
      for (float at = 0.0f; at < 0.9f; at += 0.05f) {
        figure.from_time = figure.to_time = at;
        EXPECT_LT(off(figure, "LeftHand"), kPalm)
            << item.name() << " in motion " << motion << " at " << at;
        EXPECT_LT(off(figure, "RightHand"), kPalm)
            << item.name() << " in motion " << motion << " at " << at;
      }
    }
    const auto free = [&](nanommo::Figure armed) {
      const Vector3 hand = people.BoneAt(armed, people.BoneOf("LeftHand")).at;
      armed.weapon = 0;
      return Vector3Distance(
          hand, people.BoneAt(armed, people.BoneOf("LeftHand")).at);
    };
    constexpr float kSame = 0.03f;
    figure.from = figure.to = nanommo::protocol::MOTION_WALK;
    EXPECT_GT(free(figure), kSame) << item.name();
    figure.wearing = {kShield};
    EXPECT_LT(free(figure), kSame) << item.name();
    figure.stows[1] = nanommo::kStowed;
    EXPECT_LT(off(figure, "LeftHand"), kPalm) << item.name();
    figure.wearing.clear();
    figure.stows.fill(nanommo::kStowed);
    EXPECT_LT(free(figure), kSame) << item.name();
  }
  EXPECT_GE(both, 3);
}

TEST(Characters, LowersTheBladeOfAWeaponThatStaysDrawn) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  nanommo::Characters people(content.rig, shader, content.figures);
  constexpr uint32_t kGuards = 1;
  const auto falls = [&](uint32_t weapon) {
    people.Hold(weapon, content.items.by_id.at(weapon).look());
    nanommo::Figure figure{
        .id = 1, .weapon = weapon, .to_time = 1.0f, .pose = "at rest"};
    figure.npc = weapon == kGuards;
    if (!figure.npc) {
      figure.stows.fill(nanommo::kKept);
    }
    const auto [grip, tip] = people.Blade(figure).value();
    EXPECT_GT(tip.y, 0.02f) << weapon;
    return (grip.y - tip.y) / Vector3Distance(grip, tip);
  };
  constexpr uint32_t kAshBlade = 6;
  constexpr uint32_t kSpear = 24;
  constexpr uint32_t kCrystalSword = 38;
  EXPECT_GT(falls(kGuards), 0.5f);
  EXPECT_GT(falls(kAshBlade), 0.5f);
  EXPECT_GT(falls(kCrystalSword), 0.4f);
  EXPECT_LT(falls(kSpear), 0.0f);
}

TEST(Characters, BendsTheBacksOfSkeletonsAndNotOfArmor) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  const nanommo::Characters straight(
      content.rig, content.monsters.bodies.at("skeleton"), 1.8f, shader);
  int bent = 0;
  for (const auto& [id, kind] : content.monsters.kinds) {
    const nanommo::monsters::Look& look = kind.look();
    if (look.body() != "skeleton") {
      continue;
    }
    const nanommo::Characters bones(nanommo::Hunched(content.rig, look.hunch()),
                                    content.monsters.bodies.at("skeleton"),
                                    1.8f, shader);
    for (const auto motion :
         {nanommo::protocol::MOTION_IDLE, nanommo::protocol::MOTION_WALK,
          nanommo::protocol::MOTION_RUN}) {
      const nanommo::Figure figure{.id = 1, .to = motion, .to_time = 0.3f};
      const auto at = [&](const nanommo::Characters& of, const char* joint) {
        return of.BoneAt(figure, of.BoneOf(joint)).at;
      };
      const auto ahead = [&](const nanommo::Characters& of) {
        return at(of, "Head").z - at(of, "Hips").z;
      };
      const float bend = ahead(bones) - ahead(straight);
      if (look.hunch() == 0.0f) {
        EXPECT_NEAR(bend, 0.0f, 0.001f) << kind.name();
        continue;
      }
      ++bent;
      EXPECT_GT(bend, 0.05f) << kind.name();
      EXPECT_GT(at(bones, "Head").y, 1.1f) << kind.name();
      EXPECT_GT(at(bones, "RightHand").y, 0.35f) << kind.name();
    }
  }
  EXPECT_GE(bent, 12);
}

TEST(Characters, BuildsTheCatOnItsOwnRigAtItsOwnPace) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  const nanommo::rig::Rig& rig = content.monsters.rigs.at("cat");

  nanommo::Characters cats(rig, content.monsters.bodies.at("cat"), 0.55f,
                           shader);

  EXPECT_EQ(cats.size(), 1u);
  const nanommo::Figure walking{
      .id = 1, .to = nanommo::protocol::MOTION_WALK, .to_time = 0.5f};
  const std::optional<nanommo::Gait> gait = cats.GaitOf(walking);
  ASSERT_TRUE(gait.has_value());
  EXPECT_NEAR(std::fabs(gait->footfalls[1] - gait->footfalls[0]), 0.5f, 0.05f);
  cats.MoveAt(rig.walk().speed(), rig.run().speed());
  const float loops = cats.GaitOf(walking)->loops;
  cats.MoveAt(3.0f * rig.walk().speed(), rig.run().speed());
  EXPECT_NEAR(cats.GaitOf(walking)->loops, 3.0f * loops, 1e-4f);
}

TEST(Characters, KnowsTheColorOfTheFurOfARat) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = GamesContent();

  const nanommo::Characters rats(content.monsters.rigs.at("rat"),
                                 content.monsters.bodies.at("rat"), 0.5f,
                                 LoadShaderFromMemory(nullptr, nullptr));

  const Color fur = rats.coat();
  EXPECT_NEAR(fur.r, 0x5A, 8);
  EXPECT_NEAR(fur.g, 0x50, 8);
  EXPECT_NEAR(fur.b, 0x48, 8);
}

TEST(Characters, LeavesAnIdleForAnAttackWithoutAJump) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  nanommo::Characters people(content.rig, shader, content.figures);
  people.Learn(5, content.skills.by_id.at(5).look());
  const int hand = people.BoneOf("RightHand");

  // On guard after a fight, which has the hand up.
  nanommo::Figure stands{.id = 0, .to_time = 8.0f};
  stands.stows.fill(nanommo::Stow{.rest = 3.0f});
  nanommo::Figure plain = stands;
  float moved = 0.0f;
  for (uint32_t id = 4; id < 200; id += 4) {
    stands.id = id;
    plain.id = id;
    plain.to_time = 0.0f;
    nanommo::Figure attacks = stands;
    attacks.from_time = stands.to_time;
    attacks.to = nanommo::protocol::MOTION_SKILL;
    attacks.to_skill = 5;
    attacks.to_time = 0.0f;
    attacks.blend = 0.0f;
    const Vector3 at = people.BoneAt(stands, hand).at;
    moved = std::max(moved, Vector3Distance(at, people.BoneAt(plain, hand).at));
    EXPECT_LT(Vector3Distance(people.BoneAt(attacks, hand).at, at), 0.02f)
        << id;

    attacks.to_time = 0.4f;
    attacks.blend = 1.0f;
    nanommo::Figure ran = attacks;
    ran.from = nanommo::protocol::MOTION_RUN;
    EXPECT_LT(Vector3Distance(people.BoneAt(attacks, hand).at,
                              people.BoneAt(ran, hand).at),
              1e-4f)
        << id;
  }
  EXPECT_GT(moved, 0.15f);
}

TEST(Characters, DrawsTheWildcatOnFourLegs) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(256, 256);
  nanommo::Renderer renderer(GamesContent());
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_figures(
      {{.id = 1, .monster = true, .kind = 10, .yaw = PI / 2.0f}});

  target.Render(renderer);

  const auto pixel = [&target](Vector3 at) {
    const Vector2 seen =
        GetWorldToScreenEx(at, nanommo::GameCamera(), 256, 256);
    return target.ReadPixel(seen.x, seen.y);
  };
  const nanommo::Pixel background{30, 144, 255, 255};
  const nanommo::Pixel back = pixel({0.0f, 0.52f, 0.0f});
  EXPECT_NE(back, background);
  EXPECT_GT(back.r, back.b);
  EXPECT_EQ(pixel({0.0f, 1.6f, 0.0f}), background);
}

TEST(Characters, DrawsTheSkeletonWithItsArmsDown) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(256, 256);
  nanommo::Renderer renderer(GamesContent());
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_figures({{.id = 1, .monster = true, .kind = 1}});

  target.Render(renderer);

  const auto pixel = [&target](Vector3 at) {
    const Vector2 seen =
        GetWorldToScreenEx(at, nanommo::GameCamera(), 256, 256);
    return target.ReadPixel(seen.x, seen.y);
  };
  const nanommo::Pixel background{30, 144, 255, 255};
  EXPECT_NE(pixel({0.0f, 1.5f, 0.0f}), background);
  EXPECT_EQ(pixel({0.54f, 1.05f, 0.0f}), background);
}

TEST(Characters, DrawsAPlayerStandingInTheMiddle) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer(GamesContent());
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_figures({{.id = 1, .wearing = {8}}});

  target.Render(renderer);

  const Vector2 chest =
      GetWorldToScreenEx({0.0f, 1.3f, 0.0f}, nanommo::GameCamera(), 64, 64);
  const nanommo::Pixel body = target.ReadPixel(chest.x, chest.y);
  EXPECT_GT(body.r, body.g);
  EXPECT_GT(body.g, body.b);
}

TEST(Characters, DrawsWhatAPlayerWearsOverTheirFigure) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(256, 256);
  nanommo::Content content;
  content.rig = GamesContent().rig;
  content.rig.clear_idles();
  content.figures = *nanommo::ParseFigures(R"pb(
    body {
      shape: SHAPE_LIMB
      bone: "Spine"
      from: "Hips"
      to: "Neck"
      start_radius: 0.15
      end_radius: 0.15
      color: 0xFFFFFFFF
    }
    skins: 0x40C040FF
  )pb");
  content.items = *nanommo::ParseItems(R"pb(
    items {
      id: 5
      name: "Tunic"
      equip { slot: SLOT_BODY }
      look {
        parts {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.25 y: 0.25 z: 0.25 }
          color: 0x2040E0FF
        }
      }
    }
    items {
      id: 8
      name: "Shirt"
      equip { slot: SLOT_BODY }
      look {
        dyed: true
        parts {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.25 y: 0.25 z: 0.25 }
          color: 0xFFFFFFFF
        }
      }
    }
  )pb");
  nanommo::Renderer renderer(content);
  renderer.set_background({0.0f, 0.0f, 0.0f});
  const Vector2 chest =
      GetWorldToScreenEx({0.0f, 1.3f, 0.0f}, nanommo::GameCamera(), 256, 256);

  renderer.set_figures({{.id = 1}});
  target.Render(renderer);
  const nanommo::Pixel bare = target.ReadPixel(chest.x, chest.y);
  EXPECT_GT(bare.g, bare.b);
  renderer.set_figures({{.id = 1, .wearing = {5}}});
  target.Render(renderer);
  const nanommo::Pixel dressed = target.ReadPixel(chest.x, chest.y);
  EXPECT_GT(dressed.b, dressed.g);

  renderer.set_figures({{.id = 1, .color = ORANGE, .wearing = {8}}});
  target.Render(renderer);
  const nanommo::Pixel orange = target.ReadPixel(chest.x, chest.y);
  EXPECT_GT(orange.r, orange.g);
  EXPECT_GT(orange.g, orange.b);
  renderer.set_figures({{.id = 2, .color = BLUE, .wearing = {8}}});
  renderer.Animate(5.0f);
  target.Render(renderer);
  const nanommo::Pixel blue = target.ReadPixel(chest.x, chest.y);
  EXPECT_GT(blue.b, blue.g);
  EXPECT_GT(blue.g, blue.r);
}

TEST(Characters, DrawsAFaceForEachPickOfEyes) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  constexpr int kSize = 96;
  nanommo::Offscreen target(kSize, kSize);
  const auto face = [&](const nanommo::Renderer& renderer,
                        const nanommo::Features& features) {
    target.RenderPreview(renderer, {.id = 1, .features = features},
                         {.position = {0.0f, 1.8f, 1.2f},
                          .target = {0.0f, 1.8f, 0.0f},
                          .up = {0.0f, 1.0f, 0.0f},
                          .fovy = 20.0f,
                          .projection = CAMERA_PERSPECTIVE});
    int dark = 0;
    for (int y = 0; y < kSize; ++y) {
      for (int x = 0; x < kSize; ++x) {
        const nanommo::Pixel pixel = target.ReadPixel(x, y);
        dark += pixel.a > 0 && pixel.r + pixel.g + pixel.b < 150 ? 1 : 0;
      }
    }
    return dark;
  };
  nanommo::Content content = GamesContent();
  const nanommo::Renderer renderer(content);
  content.figures.clear_eyes();
  const nanommo::Renderer blank(content);
  const int without = face(blank, {.skin = 0xFAD6B4FF});
  for (uint32_t shape = 0; shape < 3; ++shape) {
    EXPECT_GT(
        face(renderer, {.skin = 0xFAD6B4FF, .eyes = shape, .eye_lines = 0}),
        without + 40)
        << shape;
  }
}

TEST(Characters, KeepsTheBodyInsideTheStartingJacketOnEachBuild) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Content content = GamesContent();
  google::protobuf::RepeatedPtrField<nanommo::figures::Part>& parts =
      *content.items.by_id.at(8).mutable_look()->mutable_parts();
  const auto layer = std::remove_if(
      parts.begin(), parts.end(), [](const nanommo::figures::Part& part) {
        return part.shape() == nanommo::figures::Part::SHAPE_LIMB &&
               part.bone().starts_with("Spine");
      });
  ASSERT_EQ(parts.end() - layer, 2);
  parts.erase(layer, parts.end());
  const nanommo::Renderer renderer(content);
  constexpr int kSize = 32;
  nanommo::Offscreen target(kSize, kSize);

  for (uint32_t build = 0; build < 4; ++build) {
    for (const float from : {2.2f, -2.2f}) {
      target.RenderPreview(renderer,
                           {.id = 1,
                            .features = {{.skin = 0x00FF00FF, .build = build}},
                            .wearing = {8, 9, 10}},
                           {.position = {0.0f, 1.35f, from},
                            .target = {0.0f, 1.35f, 0.0f},
                            .up = {0.0f, 1.0f, 0.0f},
                            .fovy = 10.0f,
                            .projection = CAMERA_PERSPECTIVE});
      int skin = 0;
      for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
          const nanommo::Pixel pixel = target.ReadPixel(x, y);
          skin += pixel.g > 2 * pixel.r ? 1 : 0;
        }
      }
      EXPECT_EQ(skin, 0) << "build " << build << " from " << from;
    }
  }
}

TEST(Characters, KeepsTheBodyInsideAllClothesOnEachBuild) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Content content = GamesContent();
  const nanommo::Renderer renderer(content);
  constexpr int kSize = 48;
  nanommo::Offscreen target(kSize, kSize);

  for (const auto& [id, item] : content.items.by_id) {
    const bool legs = item.equip().slot() == nanommo::items::SLOT_LEGS;
    if (!legs && item.equip().slot() != nanommo::items::SLOT_BODY) {
      continue;
    }
    const float height = legs ? 0.55f : 1.35f;
    for (uint32_t build = 0; build < 4; ++build) {
      for (const float from : {2.2f, -2.2f}) {
        target.RenderPreview(
            renderer,
            {.id = 1,
             .features = {{.skin = 0x00FF00FF, .build = build}},
             .wearing = {legs ? 8 : id, legs ? id : 9, 10}},
            {.position = {0.0f, height, from},
             .target = {0.0f, height, 0.0f},
             .up = {0.0f, 1.0f, 0.0f},
             .fovy = legs ? 13.0f : 6.0f,
             .projection = CAMERA_PERSPECTIVE});
        int skin = 0;
        for (int y = 0; y < kSize; ++y) {
          for (int x = 0; x < kSize; ++x) {
            const nanommo::Pixel pixel = target.ReadPixel(x, y);
            skin += pixel.g > 2 * pixel.r ? 1 : 0;
          }
        }
        EXPECT_EQ(skin, 0) << item.name() << ", build " << build << " from "
                           << from;
      }
    }
  }
}

TEST(Characters, DrawsAHelmInPlaceOfTheHairAndACapUnderIt) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(256, 256);
  nanommo::Content content;
  content.rig = GamesContent().rig;
  content.figures = *nanommo::ParseFigures(R"pb(
    body {
      shape: SHAPE_BALL
      bone: "Head"
      size { x: 0.05 y: 0.05 z: 0.05 }
      color: 0xFFFFFFFF
    }
    skins: 0xFFFFFFFF
    hairs {
      name: "Round"
      parts {
        shape: SHAPE_BALL
        bone: "Head"
        size { x: 0.25 y: 0.25 z: 0.25 }
        color: 0xFFFFFFFF
      }
    }
    hair_colors: 0x40C040FF
  )pb");
  content.items = *nanommo::ParseItems(R"pb(
    items {
      id: 4
      name: "Cap"
      equip { slot: SLOT_HEAD }
      look {
        parts {
          shape: SHAPE_BALL
          bone: "Head"
          size { x: 0.2 y: 0.2 z: 0.2 }
          color: 0x2040E0FF
        }
      }
    }
    items {
      id: 5
      name: "Helm"
      equip { slot: SLOT_HEAD }
      look {
        covers_hair: true
        parts {
          shape: SHAPE_BALL
          bone: "Head"
          size { x: 0.2 y: 0.2 z: 0.2 }
          color: 0x2040E0FF
        }
      }
    }
  )pb");
  nanommo::Renderer renderer(content);
  renderer.set_background({0.0f, 0.0f, 0.0f});
  const Vector2 head =
      GetWorldToScreenEx({0.0f, 1.58f, 0.0f}, nanommo::GameCamera(), 256, 256);

  renderer.set_figures({{.id = 1, .wearing = {4}}});
  target.Render(renderer);
  const nanommo::Pixel cap = target.ReadPixel(head.x, head.y);
  renderer.set_figures({{.id = 1, .wearing = {5}}});
  target.Render(renderer);
  const nanommo::Pixel helm = target.ReadPixel(head.x, head.y);

  EXPECT_GT(cap.g, cap.b);
  EXPECT_GT(helm.b, helm.g);
}

TEST(Characters, LeavesOutTheHoodOfAJacketUnderARaisedOne) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(256, 256);
  nanommo::Content content;
  content.rig = GamesContent().rig;
  content.figures = *nanommo::ParseFigures(R"pb(
    body {
      shape: SHAPE_BALL
      bone: "Hips"
      size { x: 0.05 y: 0.05 z: 0.05 }
      color: 0xFFFFFFFF
    }
    skins: 0xFFFFFFFF
  )pb");
  content.items = *nanommo::ParseItems(R"pb(
    items {
      id: 5
      name: "Jacket"
      equip { slot: SLOT_BODY }
      look {
        parts {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.2 y: 0.2 z: 0.2 }
          color: 0x40C040FF
        }
        hood {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.25 y: 0.25 z: 0.25 }
          color: 0x2040E0FF
        }
      }
    }
    items {
      id: 6
      name: "Hood"
      equip { slot: SLOT_HEAD }
      look {
        covers_hood: true
        parts {
          shape: SHAPE_BALL
          bone: "Head"
          size { x: 0.05 y: 0.05 z: 0.05 }
          color: 0x2040E0FF
        }
      }
    }
  )pb");
  nanommo::Renderer renderer(content);
  renderer.set_background({0.0f, 0.0f, 0.0f});
  const Vector2 chest =
      GetWorldToScreenEx({0.0f, 1.3f, 0.0f}, nanommo::GameCamera(), 256, 256);

  renderer.set_figures({{.id = 1, .wearing = {5}}});
  target.Render(renderer);
  const nanommo::Pixel down = target.ReadPixel(chest.x, chest.y);
  renderer.set_figures({{.id = 1, .wearing = {5, 6}}});
  target.Render(renderer);
  const nanommo::Pixel up = target.ReadPixel(chest.x, chest.y);

  EXPECT_GT(down.b, down.g);
  EXPECT_GT(up.g, up.b);
}

TEST(Characters, DrawsADeadPlayerLyingOnTheGroundLongAfterTheFall) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Camera3D side{.position = {4.0f, 0.8f, 0.0f},
                      .target = {0.0f, 0.6f, 0.0f},
                      .up = {0.0f, 1.0f, 0.0f},
                      .fovy = 45.0f,
                      .projection = CAMERA_PERSPECTIVE};
  const int head =
      static_cast<int>(GetWorldToScreenEx({0.0f, 1.6f, 0.0f}, side, 64, 64).y);
  const int knee =
      static_cast<int>(GetWorldToScreenEx({0.0f, 0.5f, 0.0f}, side, 64, 64).y);
  auto top = [&](float since) {
    nanommo::Offscreen target(64, 64);
    nanommo::Renderer renderer(GamesContent());
    renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
    renderer.set_camera(side);
    renderer.set_figures({{.id = 1,
                           .wearing = {8},
                           .from = nanommo::protocol::MOTION_IDLE,
                           .from_time = since,
                           .to = nanommo::protocol::MOTION_DEAD,
                           .to_time = since,
                           .blend = std::min(since / 0.25f, 1.0f)}});
    target.Render(renderer);
    for (int y = 0; y < 64; ++y) {
      const nanommo::Pixel pixel = target.ReadPixel(32, y);
      if (pixel.b < 200 || pixel.r > 60) {
        return y;
      }
    }
    return 64;
  };

  EXPECT_LE(top(0.0f), head);
  EXPECT_GT(top(3.0f), knee);
  EXPECT_GT(top(10.0f), knee);
}

TEST(Characters, BringsTheBladeOfAMonsterDownToWhomItHits) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();

  for (const uint32_t id : kSwordsmen) {
    const Fighter fighter(content, id, shader);
    const nanommo::monsters::Fight& fight = fighter.kind.fight();
    const auto check = [&](const nanommo::Figure& figure, float far,
                           const std::string& what) {
      SCOPED_TRACE(absl::StrCat(fighter.kind.name(), " ", what, " at ", far));
      const auto blade = fighter.looks.Blade(figure);
      ASSERT_TRUE(blade.has_value());
      EXPECT_LT(std::min(blade->first.y, blade->second.y), 1.2f);
      EXPECT_LT(Misses(*blade, *figure.aim), 0.5f);
    };
    for (const float share : {0.4f, 0.7f, 1.0f}) {
      const float far = share * fight.reach();
      const Vector3 aim{0.2f, 0.0f, far};
      for (int count = 0; count < 6; ++count) {
        check(fighter.Swings(count, fight.hit_ms(), aim), far,
              absl::StrCat("swing ", count));
      }
      const auto& casts = fighter.swing.look().casts();
      for (int cast = 0; cast < casts.size(); ++cast) {
        const auto skill =
            std::ranges::find(fighter.kind.skills(), casts[cast].name(),
                              &nanommo::monsters::Skill::name);
        if (skill != fighter.kind.skills().end()) {
          check(fighter.Casts(cast, skill->telegraph_ms(), aim), far,
                casts[cast].name());
        }
      }
    }
  }
}

TEST(Characters, KeepsTheWeaponOfAPlayerOffTheGround) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  nanommo::Characters people(content.rig, shader, content.figures);
  int weapons = 0;
  for (const auto& [id, item] : content.items.by_id) {
    if (item.equip().slot() != nanommo::items::SLOT_MAIN_HAND) {
      continue;
    }
    ++weapons;
    people.Arm(id, item.look());
    for (const nanommo::protocol::Motion motion :
         {nanommo::protocol::MOTION_IDLE, nanommo::protocol::MOTION_WALK,
          nanommo::protocol::MOTION_RUN}) {
      float lowest = 10.0f;
      for (float at = 0.0f; at < 1.0f; at += 1.0f / 30.0f) {
        nanommo::Figure figure{
            .id = 1, .from = motion, .to = motion, .to_time = at};
        figure.weapon = id;
        const auto blade = people.Blade(figure);
        ASSERT_TRUE(blade.has_value());
        lowest = std::min({lowest, blade->first.y, blade->second.y});
      }
      EXPECT_GT(lowest, 0.0f) << item.name() << " in motion " << motion;
    }
  }
  EXPECT_GE(weapons, 8);
}

TEST(Characters, SwingsWithTheVariantOfAFigure) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const Fighter fighter(GamesContent(), 1, shader);
  const auto tip = [&](int count, std::optional<uint32_t> variant) {
    nanommo::Figure figure = fighter.Swings(count, 400.0f, {0.0f, 0.0f, 1.0f});
    figure.variant = variant;
    return fighter.looks.Blade(figure).value().second;
  };
  const Vector3 first = tip(0, 0);
  const Vector3 second = tip(0, 1);
  // The breath under a swing moves the tip by a few centimeters.
  const float apart = Vector3Distance(first, second);
  EXPECT_GT(apart, 0.2f);
  for (int count = 1; count < 6; ++count) {
    EXPECT_LT(Vector3Distance(tip(count, 0), first), 0.25f * apart);
    EXPECT_LT(Vector3Distance(tip(count, 1), second), 0.25f * apart);
  }
}

TEST(Characters, TreadsWaterWithTheShouldersAndTheHandsAtTheSurface) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();
  const nanommo::Characters people(content.rig, shader, content.figures);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(content.world, 0));
  nanommo::Figure figure{.id = 1};
  while (terrain.Height(figure.position.x, 0.0f) > -4.0f) {
    figure.position.x -= 1.0f;
  }
  figure.position.y = terrain.Rest({.x = figure.position.x, .z = 0.0f});

  for (int step = 0; step < 20; ++step) {
    nanommo::Immerse(figure, terrain, 0.0f, 0.1f);
    const auto height = [&](const char* joint) {
      return people.BoneAt(figure, people.BoneOf(joint)).at.y;
    };
    for (const char* shoulder : {"LeftArm", "RightArm"}) {
      EXPECT_NEAR(height(shoulder), 0.0f, 0.1f) << step;
    }
    for (const char* hand : {"LeftHand", "RightHand"}) {
      EXPECT_LT(height(hand), 0.05f) << step;
      EXPECT_GT(height(hand), -0.4f) << step;
    }
  }
}

TEST(Characters, KeepsTheFeetOfASwordsmanInPlaceBetweenItsSteps) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const Shader shader = LoadShaderFromMemory(nullptr, nullptr);
  const nanommo::Content content = GamesContent();

  std::map<std::string, float> slid;
  int steps = 0;
  int frames = 0;
  int standing = 0;
  for (const uint32_t id : kSwordsmen) {
    const Fighter fighter(content, id, shader);
    const auto walk = [&](const auto& figure_at, float length,
                          const std::string& what) {
      for (const char* foot : {"LeftToe_End", "RightToe_End"}) {
        const int bone = fighter.looks.BoneOf(foot);
        const float stands = fighter.looks.BoneAt(figure_at(0.0f), bone).at.y;
        std::optional<Vector3> planted;
        for (float ms = 0.0f; ms <= length; ms += 1000.0f / 60.0f) {
          const Vector3 at = fighter.looks.BoneAt(figure_at(ms), bone).at;
          ++frames;
          if (at.y - stands > 0.004f) {
            steps += planted ? 1 : 0;
            planted.reset();
            continue;
          }
          ++standing;
          planted = planted.value_or(at);
          const float moved = std::hypot(at.x - planted->x, at.z - planted->z);
          if (moved > 0.02f) {
            float& most =
                slid[absl::StrCat(fighter.kind.name(), " ", what, " ", foot)];
            most = std::max(most, moved);
          }
        }
      }
    };
    for (const float share : {0.4f, 1.0f}) {
      const Vector3 aim{0.0f, 0.0f, share * fighter.kind.fight().reach()};
      for (int count = 0; count < 6; ++count) {
        walk([&](float ms) { return fighter.Swings(count, ms, aim); },
             static_cast<float>(fighter.kind.fight().swing_ms()) - 1.0f,
             absl::StrCat("swing ", count, " at ", aim.z));
      }
      const auto& casts = fighter.swing.look().casts();
      for (int cast = 0; cast < casts.size(); ++cast) {
        walk([&](float ms) { return fighter.Casts(cast, ms, aim); },
             casts[cast].move().keys().rbegin()->at_ms(),
             absl::StrCat(casts[cast].name(), " at ", aim.z));
      }
    }
  }
  EXPECT_EQ(slid, (std::map<std::string, float>()));
  EXPECT_GT(steps, 60);
  EXPECT_GT(standing, frames / 2);
}
