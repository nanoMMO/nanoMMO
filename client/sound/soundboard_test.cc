#include "client/sound/soundboard.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/blows.h"
#include "client/sound/foley.h"
#include "client/sound/mixer.h"
#include "client/sound/soundscape.h"
#include "client/sound/synth.h"
#include "client/sound/takes.h"
#include "common/content/content.h"

namespace {

using nanommo::Contact;
using nanommo::Figure;
using nanommo::Gait;
using nanommo::Mixer;
using nanommo::Role;
using nanommo::Samples;
using nanommo::Soundboard;
using nanommo::Takes;

constexpr float kFrame = 1.0f / 60.0f;
constexpr uint32_t kSkeleton = 1;
constexpr uint32_t kTower = 7;
constexpr uint32_t kHorse = 25;
constexpr uint32_t kLivingArmor = 26;
constexpr uint32_t kStrike = 5;
constexpr uint32_t kSword = 1;

const nanommo::Content& Data() {
  static const nanommo::Content content =
      nanommo::ReadContent(NANOMMO_CONTENT).value();
  return content;
}

Figure You() { return {.id = 1, .you = true, .weapon = kSword}; }

Figure Monster(uint32_t id, uint32_t kind, float z = 1.5f) {
  return {.id = id,
          .monster = true,
          .kind = kind,
          .health = 100,
          .max_health = 100,
          .position = {0.0f, 0.0f, z}};
}

Contact Blow(std::vector<uint32_t> struck, uint32_t player = 1) {
  return {.player = player,
          .skill = kStrike,
          .weapon = kSword,
          .struck = std::move(struck)};
}

struct Moment {
  std::vector<Figure> figures;
  std::vector<Contact> contacts;
  std::optional<Gait> gait;
};

Samples Heard(Soundboard& board, const Moment& moment) {
  board.Hear({.figures = moment.figures,
              .contacts = moment.contacts,
              .gait = [&](const Figure&) { return moment.gait; },
              .ground = [](const Figure&) { return nanommo::Ground::kGrass; }},
             kFrame);
  const auto length = static_cast<std::size_t>(nanommo::SamplesIn(kFrame));
  Samples left(length);
  Samples right(length);
  board.mixer().Fill(left, right);
  return left;
}

}  // namespace

TEST(Soundboard, PlaysABlowOnTheFrameOfItsContact) {
  for (const uint32_t kind : {kHorse, kSkeleton}) {
    Soundboard board(Data(), Takes::On::kWork);
    const std::vector<Figure> figures = {You(), Monster(7, kind)};
    EXPECT_FLOAT_EQ(nanommo::Peak(Heard(board, {.figures = figures})), 0.0f);

    const Samples hit =
        Heard(board, {.figures = figures, .contacts = {Blow({7})}});

    EXPECT_GE(board.mixer().Count(Role::kYourHit), 1u);
    EXPECT_GT(nanommo::Peak(Samples(hit.begin(), hit.begin() + 300)), 0.1f);
  }
}

TEST(Soundboard, PlaysNoBlowForAMiss) {
  Soundboard board(Data(), Takes::On::kWork);
  const std::vector<Figure> figures = {You(), Monster(7, kHorse, 30.0f)};
  Heard(board, {.figures = figures});

  const Samples miss =
      Heard(board, {.figures = figures, .contacts = {Blow({})}});

  EXPECT_EQ(board.mixer().Count(), 0u);
  EXPECT_FLOAT_EQ(nanommo::Peak(miss), 0.0f);
}

TEST(Soundboard, PlaysAnImpactOnHardMaterialsAndTheHitOfTheSkillOnTheRest) {
  const auto shots = [](uint32_t kind) {
    Soundboard board(Data(), Takes::On::kWork);
    const std::vector<Figure> figures = {You(), Monster(7, kind)};
    Heard(board, {.figures = figures, .contacts = {Blow({7})}});
    return board.mixer().Count(Role::kYourHit);
  };

  EXPECT_EQ(shots(kSkeleton), 1u);
  EXPECT_EQ(shots(kLivingArmor), 1u);
  EXPECT_EQ(shots(kHorse), 2u);
}

TEST(Soundboard, KeepsYourBlowInACrowdOnOneSkeleton) {
  Soundboard board(Data(), Takes::On::kThread);
  std::vector<Figure> figures = {You(), Monster(7, kSkeleton)};
  std::vector<Contact> contacts;
  for (uint32_t id = 2; id <= 20; ++id) {
    figures.push_back({.id = id, .weapon = kSword});
    contacts.push_back(Blow({7}, id));
  }
  Heard(board, {.figures = figures});
  board.takes().Finish();
  Heard(board, {.figures = figures, .contacts = contacts});
  EXPECT_EQ(board.mixer().Count(Role::kHit), 1u);

  Heard(board, {.figures = figures, .contacts = {Blow({7})}});

  EXPECT_EQ(board.mixer().Count(Role::kYourHit), 1u);
  EXPECT_LE(board.mixer().Count(), Mixer::kVoices);
}

TEST(Soundboard, PlaysTheAirOfASwingAheadOfItsBlow) {
  for (const uint32_t target : {0u, 7u, 8u}) {
    Soundboard board(Data(), Takes::On::kWork);
    std::vector<Figure> figures = {You(), Monster(7, kHorse),
                                   Monster(8, kSkeleton)};
    Heard(board, {.figures = figures});
    figures[0].to = nanommo::protocol::MOTION_SKILL;
    figures[0].to_skill = kStrike;
    figures[0].casts = 1;
    figures[0].target = target;

    Heard(board, {.figures = figures});

    EXPECT_EQ(board.mixer().Count(Role::kYourSkill), 1u);
    EXPECT_EQ(board.mixer().Count(Role::kYourHit), 0u);
  }
}

TEST(Soundboard, PlaysTheBallOfATowerOnceItLands) {
  Soundboard board(Data(), Takes::On::kWork);
  Figure tower = Monster(9, kTower, 6.0f);
  tower.tower = true;
  tower.swing = 2.4f;
  tower.hit = 1.1f;
  tower.to = nanommo::protocol::MOTION_ATTACK;
  tower.aim = Vector3{0.0f, 0.0f, 1.0f};
  float before = 0.0f;
  float after = 0.0f;
  while (tower.to_time < 1.5f) {
    const float peak = nanommo::Peak(Heard(board, {.figures = {You(), tower}}));
    (tower.to_time < 1.05f ? before : after) =
        std::max(tower.to_time < 1.05f ? before : after, peak);
    tower.to_time += kFrame;
  }
  EXPECT_EQ(board.mixer().Count(Role::kSkill), 1u);
  EXPECT_LT(before, 0.01f);
  EXPECT_GT(after, 0.1f);
}

TEST(Soundboard, PlaysWhatGoesIntoTheBag) {
  for (const bool gold : {false, true}) {
    Soundboard board(Data(), Takes::On::kWork);
    EXPECT_FLOAT_EQ(nanommo::Peak(Heard(board, {})), 0.0f);
    board.PickUp(gold);
    float peak = 0.0f;
    for (int frame = 0; frame < 12; ++frame) {
      peak = std::max(peak, nanommo::Peak(Heard(board, {})));
    }
    EXPECT_EQ(board.mixer().Count(Role::kCall), 1u);
    EXPECT_GT(peak, 0.1f);
  }
}

TEST(Soundboard, PlaysADashOnceAndNotAtFirstSight) {
  Soundboard board(Data(), Takes::On::kWork);
  std::vector<Figure> figures = {You(), {.id = 2, .weapon = kSword}};
  figures[1].rush.count = 4;
  Heard(board, {.figures = figures});
  EXPECT_EQ(board.mixer().Count(), 0u);

  ++figures[0].rush.count;
  ++figures[1].rush.count;
  Heard(board, {.figures = figures});
  Heard(board, {.figures = figures});

  EXPECT_EQ(board.mixer().Count(Role::kYourSkill), 1u);
  EXPECT_EQ(board.mixer().Count(Role::kSkill), 1u);
}

TEST(Soundboard, PlaysTheStepsOfTheGround) {
  Soundboard board(Data(), Takes::On::kWork);
  Figure you = You();
  you.to = nanommo::protocol::MOTION_RUN;
  const auto at = [&](float loops) {
    Heard(board, {.figures = {you}, .gait = Gait{.loops = loops}});
    return board.mixer().Count(Role::kYourStep);
  };
  EXPECT_EQ(at(0.4f), 0u);
  EXPECT_EQ(at(0.6f), 1u);

  board.takes().Finish();
  const auto step = [](uint32_t seed) {
    return nanommo::Pack({.left = nanommo::Step(nanommo::Ground::kGrass, seed)})
        ->samples;
  };
  std::set<std::vector<int16_t>> made;
  std::set<std::vector<int16_t>> wanted;
  for (uint32_t seed = 1; seed <= 8; ++seed) {
    wanted.insert(step(seed));
  }
  for (int i = 0; i < 200; ++i) {
    made.insert(board.takes()
                    .Next(Soundboard::StepKey(nanommo::Ground::kGrass))
                    ->samples);
  }
  EXPECT_EQ(made, wanted);
}

TEST(Soundboard, HitsHardestWithTheLastSwingAndWithTheOneThatKills) {
  const nanommo::skills::Skill& strike = Data().skills.by_id.at(kStrike);

  EXPECT_EQ(nanommo::WeightOf(strike, Blow({7}), 0.0f, false),
            nanommo::Weight::kLight);
  EXPECT_EQ(nanommo::WeightOf(strike, Blow({7}), 1.0f, false),
            nanommo::Weight::kHeavy);
  EXPECT_EQ(nanommo::WeightOf(strike, Blow({7}), 0.0f, true),
            nanommo::Weight::kFinal);
}

TEST(Soundboard, StaysUnderTheTopWithTwentyFightersAtOnce) {
  Soundboard board(Data(), Takes::On::kThread);
  std::vector<Figure> figures = {You(), Monster(7, kHorse),
                                 Monster(8, kSkeleton)};
  std::vector<Contact> contacts;
  for (uint32_t id = 1; id <= 20; ++id) {
    if (id > 1) {
      figures.push_back({.id = id, .weapon = kSword});
    }
    contacts.push_back(Blow({id % 2 == 0 ? 7u : 8u}, id));
  }
  Heard(board, {.figures = figures});
  board.takes().Finish();

  float peak = 0.0f;
  for (int round = 0; round < 60; ++round) {
    peak = std::max(
        peak,
        nanommo::Peak(Heard(
            board, {.figures = figures,
                    .contacts =
                        round % 10 == 0 ? contacts : std::vector<Contact>()})));
  }

  EXPECT_GT(peak, 0.2f);
  EXPECT_LE(peak, Mixer::kCeiling);
}
