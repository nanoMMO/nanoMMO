#include "client/figures/idles.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "gtest/gtest.h"

#include "client/figures/rig.h"
#include "client/render/login_scene.h"
#include "common/content/content.h"
#include "common/content/rig.h"

namespace {
using nanommo::Figure;
using nanommo::Hands;
using nanommo::Idles;
using nanommo::Stow;
using List = google::protobuf::RepeatedPtrField<nanommo::rig::Idle>;

constexpr float kFrame = 1.0f / 60.0f;

using Worst = std::map<std::string, float>;

struct Stage {
  Stage(const nanommo::rig::Rig& rig, const List& idles)
      : list(idles),
        model(nanommo::RigModel(nanommo::Skeleton(rig, 0))),
        rigging(rig, std::nullopt, model),
        idles(list, rigging) {
    int count = 0;
    ModelAnimation* clips = nanommo::Bake(rig, model, &count);
    stands.assign(clips[0].keyframePoses[0],
                  clips[0].keyframePoses[0] + model.skeleton.boneCount);
    UnloadModelAnimations(clips, count);
  }
  ~Stage() { UnloadModel(model); }
  Stage(const Stage&) = delete;
  Stage& operator=(const Stage&) = delete;

  std::set<std::string> Played(uint32_t id, float seconds,
                               const Hands& hands = {}) const {
    std::set<std::string> names;
    for (const Idles::Playing& playing : idles.At(id, seconds, hands)) {
      names.insert(list[playing.idle].name());
    }
    return names;
  }

  std::set<std::string> PlayedByAll(const Hands& hands) const {
    std::set<std::string> names;
    for (uint32_t id = 1; id <= 60; ++id) {
      for (float seconds = 0.0f; seconds < 120.0f; seconds += 0.5f) {
        names.merge(Played(id, seconds, hands));
      }
    }
    return names;
  }

  std::vector<Vector3> Pose(uint32_t id, float seconds,
                            const Hands& hands = {}) const {
    std::ranges::copy(stands, model.currentPose);
    std::vector<nanommo::PlayedMove> moves;
    for (const Idles::Playing& playing : idles.At(id, seconds, hands)) {
      moves.push_back(idles.MoveOf(playing));
    }
    Model posed = model;
    rigging.Pose(moves, nanommo::Bend(), posed);
    std::vector<Vector3> joints;
    for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
         ++bone) {
      joints.push_back(model.currentPose[bone].translation);
    }
    return joints;
  }

  List list;
  Model model;
  std::vector<Transform> stands;
  nanommo::Rigging rigging;
  Idles idles;
};

const nanommo::Content& Game() {
  static const nanommo::Content content =
      *nanommo::ReadContent(NANOMMO_CONTENT);
  return content;
}

std::set<uint32_t> NpcsIn(const List& idles) {
  std::set<uint32_t> kinds;
  for (const nanommo::rig::Idle& idle : idles) {
    kinds.insert(idle.npcs().begin(), idle.npcs().end());
  }
  return kinds;
}

Figure Standing(float rest, float share) {
  Figure figure{.id = 3, .to_time = 2.0f};
  figure.stows.fill(Stow{.rest = rest, .share = share});
  return figure;
}

}  // namespace

TEST(Idles, SlotsFollowEachOtherWithoutAGap) {
  for (uint32_t id = 1; id <= 40; ++id) {
    nanommo::Slot before = nanommo::StanceSlot(id, 0.0f);
    EXPECT_EQ(before.index, -1);
    for (float seconds = kFrame; seconds < 200.0f; seconds += kFrame) {
      const nanommo::Slot now = nanommo::StanceSlot(id, seconds);
      EXPECT_GE(now.left, 0.0f);
      if (now.index == before.index) {
        EXPECT_NEAR(now.left, before.left - kFrame, 1e-3f);
      } else {
        EXPECT_EQ(now.index, before.index + 1);
        EXPECT_LE(now.into, kFrame + 1e-3f);
        EXPECT_GE(now.into + now.left, 10.0f);
      }
      before = now;
    }
  }
}

TEST(Idles, PicksTheSameForTheSameIdAndTime) {
  const Stage one(Game().rig, Game().rig.idles());
  const Stage other(Game().rig, Game().rig.idles());
  int different = 0;
  for (uint32_t id = 1; id <= 50; ++id) {
    for (float seconds = 0.0f; seconds < 60.0f; seconds += 1.3f) {
      EXPECT_EQ(one.idles.At(id, seconds, {}), other.idles.At(id, seconds, {}));
      different +=
          one.Played(id, seconds) != one.Played(id + 1, seconds) ? 1 : 0;
    }
  }
  EXPECT_GT(different, 1500);
}

TEST(Idles, PlaysEachOfTheListInTime) {
  const auto covers = [](const nanommo::rig::Rig& rig, const List& idles,
                         const std::string& whose) {
    const Stage stage(rig, idles);
    std::set<std::string> played = stage.PlayedByAll({});
    played.merge(
        stage.PlayedByAll({.calm = 0.0f, .free = 0.0f, .ready = 9.0f}));
    for (const uint32_t npc : NpcsIn(idles)) {
      played.merge(
          stage.PlayedByAll({.npc = npc, .stopped = true, .cold = 1.0f}));
    }
    for (const Idles::Playing& playing : stage.idles.Petted(0.1f)) {
      played.insert(idles[playing.idle].name());
    }
    for (const nanommo::rig::Idle& idle : idles) {
      const bool moves = nanommo::LengthOf(idle.move()) > 0;
      EXPECT_EQ(played.contains(idle.name()), moves)
          << whose << " " << idle.name();
    }
  };
  covers(Game().rig, Game().rig.idles(), "people");
  for (const auto& [name, body] : Game().monsters.bodies) {
    const auto own = Game().monsters.rigs.find(body.rig());
    const nanommo::rig::Rig& rig =
        own != Game().monsters.rigs.end() ? own->second : Game().rig;
    covers(rig, body.idles().empty() ? rig.idles() : body.idles(), name);
  }
}

TEST(Idles, KeepsFullHandsAndALadenBackOutOfTheirWay) {
  const Stage stage(Game().rig, Game().rig.idles());
  const std::set<std::string> free = stage.PlayedByAll({});
  const std::set<std::string> full = stage.PlayedByAll({.full = true});
  const std::set<std::string> laden = stage.PlayedByAll({.laden = true});
  EXPECT_TRUE(free.contains("arms crossed"));
  EXPECT_TRUE(free.contains("hands behind the back"));
  EXPECT_TRUE(laden.contains("arms crossed"));
  EXPECT_FALSE(laden.contains("hands behind the back"));
  EXPECT_GT(full.size(), 8u);
  for (const nanommo::rig::Idle& idle : stage.list) {
    EXPECT_FALSE(idle.free_hands() && full.contains(idle.name()))
        << idle.name();
  }
}

TEST(Idles, WaitsForTheWeaponsToBePutAway) {
  const Hands drawn =
      nanommo::HandsOf(Standing(3.0f, 0.0f), true, false, false);
  EXPECT_EQ(drawn.calm, 0.0f);
  EXPECT_EQ(drawn.free, 0.0f);
  EXPECT_FLOAT_EQ(drawn.ready, 2.0f);
  const Hands lowering =
      nanommo::HandsOf(Standing(Stow::kRest - 0.2f, 0.0f), true, false, false);
  EXPECT_NEAR(lowering.ready, 0.2f, 1e-4f);
  const Hands hanging =
      nanommo::HandsOf(Standing(Stow::kRest, Stow::kHung), true, false, false);
  EXPECT_GT(hanging.calm, 0.5f);
  EXPECT_EQ(hanging.free, 0.0f);
  const Hands away =
      nanommo::HandsOf(Standing(Stow::kRest, 1.0f), true, false, false);
  EXPECT_EQ(away.free, 1.0f);
  EXPECT_EQ(away.ready, 0.0f);
  EXPECT_TRUE(away.laden);
  EXPECT_FALSE(
      nanommo::HandsOf(Standing(Stow::kRest, 1.0f), false, false, false).laden);

  const Stage stage(Game().rig, Game().rig.idles());
  EXPECT_EQ(stage.PlayedByAll(drawn), std::set<std::string>{"on guard"});
  EXPECT_FALSE(stage.PlayedByAll(away).contains("on guard"));
  EXPECT_TRUE(stage.PlayedByAll(away).contains("arms crossed"));
}

TEST(Idles, HoldsTheWeaponOfAFigureThatKeepsItOut) {
  Figure kept{.id = 3};
  kept.stows.fill(nanommo::kKept);
  EXPECT_TRUE(nanommo::HandsOf(kept, true, false, false).full);
  EXPECT_FALSE(nanommo::HandsOf(kept, false, false, false).full);
  EXPECT_EQ(nanommo::HandsOf(kept, true, false, false).calm, 1.0f);
}

TEST(Idles, GivesAnNpcWhatItsKindDoes) {
  const Stage stage(Game().rig, Game().rig.idles());
  const std::set<std::string> guard =
      stage.PlayedByAll({.full = true, .free = 0.0f, .npc = 10});
  const std::set<std::string> merchant = stage.PlayedByAll({.npc = 2});
  EXPECT_TRUE(guard.contains("hand on the sword"));
  EXPECT_FALSE(guard.contains("put the goods in order"));
  EXPECT_TRUE(merchant.contains("put the goods in order"));
  EXPECT_FALSE(merchant.contains("hand on the sword"));
  EXPECT_TRUE(merchant.contains("arms crossed"));
  for (const std::string& name : stage.PlayedByAll({})) {
    const auto idle =
        std::ranges::find(stage.list, name, &nanommo::rig::Idle::name);
    EXPECT_TRUE(idle->npcs().empty()) << name;
  }
}

TEST(Idles, LooksRoundOnceAnNpcHasStopped) {
  const Stage stage(Game().rig, Game().rig.idles());
  const std::set<std::string> looks{"look along the wall"};
  for (uint32_t id = 1; id <= 20; ++id) {
    EXPECT_EQ(stage.Played(id, 1.0f, {.npc = 1, .stopped = true}), looks);
    EXPECT_NE(stage.Played(id, 1.0f, {.npc = 1}), looks);
    EXPECT_NE(stage.Played(id, 1.0f, {.npc = 2, .stopped = true}), looks);
  }
}

TEST(Idles, LeavesAnNpcToAPlayer) {
  const Stage stage(Game().rig, Game().rig.idles());
  EXPECT_FALSE(stage.PlayedByAll({.npc = 1}).empty());
  EXPECT_TRUE(stage.PlayedByAll({.npc = 1, .heed = 1.0f}).empty());
}

TEST(Idles, StampsTheFeetInTheColdAlone) {
  const Stage stage(Game().rig, Game().rig.idles());
  const auto stamps = [&](float cold) {
    return stage.PlayedByAll({.npc = 10, .cold = cold})
        .contains("stamp the feet");
  };
  EXPECT_TRUE(stamps(1.0f));
  EXPECT_FALSE(stamps(0.0f));
}

TEST(Idles, HoldsTheOneThatIsNamed) {
  const Stage stage(Game().rig, Game().rig.idles());
  const std::vector<Idles::Playing> held =
      stage.idles.Held(nanommo::LoginScene::kPose);
  ASSERT_EQ(held.size(), 1u);
  EXPECT_EQ(stage.list[held[0].idle].name(), nanommo::LoginScene::kPose);
  EXPECT_GT(held[0].ms, 0.0f);
  EXPECT_TRUE(stage.idles.Held("no such pose").empty());
}

TEST(Idles, MovesWithoutAJump) {
  constexpr float kFastest = 12.0f;
  const auto check = [](const nanommo::rig::Rig& rig, const List& idles,
                        const std::string& whose) {
    const Stage stage(rig, idles);
    const float most = kFastest * std::max(1.0f, nanommo::HeightOf(rig) / 1.8f);
    Worst fastest;
    const auto moves = [&](uint32_t id, const Hands& hands) {
      std::vector<Vector3> before = stage.Pose(id, 0.0f, hands);
      for (float seconds = kFrame; seconds < 70.0f; seconds += kFrame) {
        const std::vector<Vector3> now = stage.Pose(id, seconds, hands);
        for (std::size_t bone = 0; bone < now.size(); ++bone) {
          const float speed = Vector3Distance(now[bone], before[bone]) / kFrame;
          if (speed > most) {
            float& worst = fastest[absl::StrCat(
                stage.model.skeleton.bones[bone].name, " in ",
                absl::StrJoin(stage.Played(id, seconds, hands), " and "))];
            worst = std::max(worst, speed);
          }
        }
        before = now;
      }
    };
    for (uint32_t id = 1; id <= 12; ++id) {
      moves(id, {});
    }
    for (const uint32_t npc : NpcsIn(idles)) {
      moves(npc, {.npc = npc, .stopped = true, .cold = 1.0f});
      moves(npc + 20, {.npc = npc, .stopped = true, .cold = 1.0f});
    }
    EXPECT_EQ(fastest, Worst()) << whose << ", up to " << most;
  };
  check(Game().rig, Game().rig.idles(), "people");
  for (const auto& [name, body] : Game().monsters.bodies) {
    const auto own = Game().monsters.rigs.find(body.rig());
    const nanommo::rig::Rig& rig =
        own != Game().monsters.rigs.end() ? own->second : Game().rig;
    check(rig, body.idles().empty() ? rig.idles() : body.idles(), name);
  }
}

TEST(Idles, KeepsTheFeetOverTheGroundAndThePlantedOnesStill) {
  const auto check = [](const nanommo::rig::Rig& rig, const List& idles,
                        const std::string& whose) {
    const Stage stage(rig, idles);
    const std::vector<nanommo::LegBones>& legs = stage.rigging.legs();
    Worst sunk;
    Worst slid;
    const auto stands = [&](uint32_t id, const Hands& hands) {
      for (float seconds = 0.0f; seconds < 70.0f; seconds += 4.0f * kFrame) {
        const std::vector<Vector3> now = stage.Pose(id, seconds, hands);
        std::set<int> tracked;
        for (const Idles::Playing& playing :
             stage.idles.At(id, seconds, hands)) {
          for (const auto& path : stage.idles.MoveOf(playing).move->paths) {
            if (path.foot) {
              tracked.insert(path.limb);
            }
          }
        }
        for (std::size_t i = 0; i < legs.size(); ++i) {
          const Vector3 bound = stage.stands[legs[i].ankle].translation;
          const std::string playing =
              absl::StrJoin(stage.Played(id, seconds, hands), " and ");
          const float under = 0.7f * bound.y - now[legs[i].ankle].y;
          if (under > 0.01f) {
            sunk[playing] = std::max(sunk[playing], under);
          }
          const float moved = Vector3Distance(now[legs[i].ankle], bound);
          if (!tracked.contains(static_cast<int>(i)) && moved > 0.005f) {
            slid[playing] = std::max(slid[playing], moved);
          }
        }
      }
    };
    for (uint32_t id = 1; id <= 12; ++id) {
      stands(id, {});
    }
    for (const uint32_t npc : NpcsIn(idles)) {
      stands(npc, {.npc = npc, .stopped = true, .cold = 1.0f});
      stands(npc + 20, {.npc = npc, .stopped = true, .cold = 1.0f});
    }
    EXPECT_EQ(sunk, Worst()) << whose;
    EXPECT_EQ(slid, Worst()) << whose;
  };
  check(Game().rig, Game().rig.idles(), "people");
  for (const auto& [name, body] : Game().monsters.bodies) {
    const auto own = Game().monsters.rigs.find(body.rig());
    const nanommo::rig::Rig& rig =
        own != Game().monsters.rigs.end() ? own->second : Game().rig;
    check(rig, body.idles().empty() ? rig.idles() : body.idles(), name);
  }
}
