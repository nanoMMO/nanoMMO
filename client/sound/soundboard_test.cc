#include "client/sound/soundboard.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/figures/blows.h"
#include "client/figures/topple.h"
#include "client/sound/foley.h"
#include "client/sound/mixer.h"
#include "client/sound/recordings.h"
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
using nanommo::Topple;

constexpr float kFrame = 1.0f / 60.0f;
constexpr uint32_t kSkeleton = 1;
constexpr uint32_t kTower = 7;
constexpr uint32_t kBoneHound = 13;
constexpr uint32_t kHorse = 25;
constexpr uint32_t kLivingArmor = 26;
constexpr uint32_t kThrust = 1;
constexpr uint32_t kPhoenixArc = 8;
constexpr uint32_t kStrike = 5;
constexpr uint32_t kMining = 43;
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
  std::vector<Topple> toppled;
  std::optional<Gait> gait;
};

Samples Heard(Soundboard& board, const Moment& moment) {
  board.Hear({.figures = moment.figures,
              .contacts = moment.contacts,
              .toppled = moment.toppled,
              .gait = [&](const Figure&) { return moment.gait; },
              .ground = [](const Figure&) { return nanommo::Ground::kGrass; }},
             kFrame);
  const auto length = static_cast<std::size_t>(nanommo::SamplesIn(kFrame));
  Samples left(length);
  Samples right(length);
  board.mixer().Fill(left, right);
  return left;
}

std::size_t BytesOf(const nanommo::Stereo& sound) {
  return 2 * sizeof(int16_t) * sound.left.size();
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

TEST(Soundboard, PlaysAHarvestOncePerSwing) {
  for (const uint32_t pose : {43u, 44u}) {
    Soundboard board(Data(), Takes::On::kWork);
    Figure harvester = You();
    harvester.to = nanommo::protocol::MOTION_SKILL;
    harvester.to_skill = pose;
    Heard(board, {.figures = {harvester}});
    EXPECT_EQ(board.mixer().Count(Role::kYourHit), 1u);
    harvester.to_time = 0.3f;
    Heard(board, {.figures = {harvester}});
    EXPECT_EQ(board.mixer().Count(Role::kYourHit), 1u);
    harvester.to_time = 0.0f;
    Heard(board, {.figures = {harvester}});
    EXPECT_EQ(board.mixer().Count(Role::kYourHit), 2u);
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

TEST(Soundboard, PlaysTheRecordingOfASkillFromItsStart) {
  const auto recordings = nanommo::SkillRecordings(Data().skills);
  Soundboard board(Data(), Takes::On::kWork, recordings);
  const std::size_t before = board.takes().bytes();
  Figure you = You();
  you.to = nanommo::protocol::MOTION_SKILL;
  you.to_skill = kPhoenixArc;

  Heard(board, {.figures = {you}});

  EXPECT_EQ(board.mixer().Count(Role::kYourSkill), 1u);
  EXPECT_EQ(board.takes().bytes() - before,
            BytesOf(nanommo::CastOf(recordings.at(kPhoenixArc))));
}

TEST(Soundboard, PlaysTheRecordedHitOnAllMaterialsAndNotForAMiss) {
  const auto shots = [](std::vector<uint32_t> struck, uint32_t kind) {
    Soundboard board(Data(), Takes::On::kWork,
                     nanommo::SkillRecordings(Data().skills));
    Contact blow = Blow(std::move(struck));
    blow.skill = kThrust;
    Heard(board, {.figures = {You(), Monster(7, kind)}, .contacts = {blow}});
    return board.mixer().Count(Role::kYourHit);
  };

  EXPECT_EQ(shots({7}, kHorse), 1u);
  EXPECT_EQ(shots({7}, kSkeleton), 2u);
  EXPECT_EQ(shots({}, kHorse), 0u);
}

TEST(Soundboard, PlaysTheRecordedPickaxeOncePerSwing) {
  Soundboard board(Data(), Takes::On::kWork,
                   nanommo::SkillRecordings(Data().skills));
  Figure miner = You();
  miner.to = nanommo::protocol::MOTION_SKILL;
  miner.to_skill = kMining;
  Heard(board, {.figures = {miner}});
  EXPECT_EQ(board.mixer().Count(Role::kYourHit), 1u);
  miner.to_time = 0.3f;
  Heard(board, {.figures = {miner}});
  EXPECT_EQ(board.mixer().Count(Role::kYourHit), 1u);
  miner.to_time = 0.0f;
  Heard(board, {.figures = {miner}});
  EXPECT_EQ(board.mixer().Count(Role::kYourHit), 2u);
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

TEST(Soundboard, PlaysTheCollapseOfATowerOnceAndFainterFromAfar) {
  float near = 0.0f;
  float far = 0.0f;
  for (const float away : {10.0f, 60.0f}) {
    Soundboard board(Data(), Takes::On::kWork);
    float& peak = away < 20.0f ? near : far;
    Heard(board, {.toppled = {{.foot = {0.0f, 0.0f, away}}}});
    for (int frame = 0; frame < 90; ++frame) {
      peak = std::max(peak, nanommo::Peak(Heard(board, {})));
    }
    EXPECT_EQ(board.mixer().Count(Role::kHit), 1u);
  }
  EXPECT_GT(far, 0.05f);
  EXPECT_GT(near, 1.5f * far);
}

TEST(Soundboard, PlaysWhatGoesIntoTheBag) {
  Soundboard board(Data(), Takes::On::kWork);
  EXPECT_FLOAT_EQ(nanommo::Peak(Heard(board, {})), 0.0f);
  board.PickUp();
  float peak = 0.0f;
  for (int frame = 0; frame < 12; ++frame) {
    peak = std::max(peak, nanommo::Peak(Heard(board, {})));
  }
  EXPECT_EQ(board.mixer().Count(Role::kCall), 1u);
  EXPECT_GT(peak, 0.1f);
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

TEST(Crowd, GetsQuieterWithEachWhoJoinsAndForgetsThem) {
  nanommo::Crowd crowd;
  EXPECT_FLOAT_EQ(crowd.Join(0.2f), 1.0f);
  EXPECT_FLOAT_EQ(crowd.Join(0.8f), 1.0f);
  for (int i = 0; i < 3; ++i) {
    crowd.Join();
  }
  EXPECT_FLOAT_EQ(crowd.Join(0.0f), 0.5f);
  crowd.Update(10.0f);
  EXPECT_FLOAT_EQ(crowd.Join(), 1.0f);
}

TEST(Soundboard, RattlesOnTheStepsOfBonesInOneVoice) {
  const auto rattles = [](const Figure& figure) {
    Soundboard board(Data(), Takes::On::kWork);
    for (const float loops : {0.4f, 0.6f}) {
      Heard(board, {.figures = {figure}, .gait = Gait{.loops = loops}});
    }
    EXPECT_EQ(
        board.mixer().Count(Role::kStep) + board.mixer().Count(Role::kYourStep),
        1u);
    const bool plain =
        board.takes().Next(Soundboard::StepKey(nanommo::Ground::kGrass)) !=
        nullptr;
    const bool bones = board.takes().Next(Soundboard::StepKey(
                           nanommo::Ground::kGrass, true)) != nullptr;
    EXPECT_NE(plain, bones);
    return bones;
  };

  EXPECT_TRUE(rattles(Monster(7, kSkeleton)));
  EXPECT_FALSE(rattles(Monster(7, kHorse)));
  EXPECT_FALSE(rattles(Monster(7, kLivingArmor)));
  EXPECT_FALSE(rattles(You()));
}

TEST(Soundboard, CrumblesASkeletonOnceAndNotAtFirstSight) {
  for (const uint32_t kind : {kSkeleton, kLivingArmor, kHorse}) {
    Soundboard board(Data(), Takes::On::kWork);
    std::vector<Figure> figures = {You(), Monster(7, kind), Monster(8, kind)};
    figures[2].to = nanommo::protocol::MOTION_DEAD;
    Heard(board, {.figures = figures});
    EXPECT_EQ(board.mixer().Count(), 0u);

    figures[1].to = nanommo::protocol::MOTION_DEAD;
    float peak = nanommo::Peak(Heard(board, {.figures = figures}));
    for (int frame = 0; frame < 20; ++frame) {
      peak = std::max(peak, nanommo::Peak(Heard(board, {.figures = figures})));
    }

    EXPECT_EQ(board.mixer().Count(Role::kHit), kind == kSkeleton ? 1u : 0u);
    EXPECT_EQ(peak > 0.1f, kind == kSkeleton);
  }
}

TEST(Soundboard, LandsTheBonesAsTheBodyIsDown) {
  constexpr std::size_t kWindow = 12;
  for (const auto& [kind, down] :
       {std::pair{kSkeleton, 1.4f}, std::pair{kBoneHound, 0.7f}}) {
    Soundboard board(Data(), Takes::On::kWork);
    std::vector<Figure> figures = {Monster(7, kind)};
    Heard(board, {.figures = figures});
    figures[0].to = nanommo::protocol::MOTION_DEAD;
    std::vector<float> power;
    for (int frame = 0; frame < 150; ++frame) {
      float sum = 0.0f;
      for (const float sample : Heard(board, {.figures = figures})) {
        sum += sample * sample;
      }
      power.push_back(sum);
    }
    float most = 0.0f;
    float at = 0.0f;
    for (std::size_t i = 0; i + kWindow <= power.size(); ++i) {
      const float sum =
          std::accumulate(power.begin() + i, power.begin() + i + kWindow, 0.0f);
      if (sum > most) {
        most = sum;
        at = kFrame * (static_cast<float>(i) + kWindow / 2.0f);
      }
    }
    EXPECT_NEAR(at, down + 0.07f, 0.15f) << kind;
  }
}

TEST(Soundboard, LeavesVoicesForHitsAsACampOfSkeletonsFallsApart) {
  Soundboard board(Data(), Takes::On::kWork);
  std::vector<Figure> figures;
  for (uint32_t id = 1; id <= 10; ++id) {
    figures.push_back(Monster(id, kSkeleton));
  }
  Heard(board, {.figures = figures});
  for (Figure& figure : figures) {
    figure.to = nanommo::protocol::MOTION_DEAD;
  }

  Heard(board, {.figures = figures});

  EXPECT_LT(board.mixer().Count(Role::kHit), Mixer::MostOf(Role::kHit));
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
