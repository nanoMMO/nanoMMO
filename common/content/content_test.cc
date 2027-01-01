#include "common/content/content.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/substitute.h"
#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/figures.h"
#include "common/content/items.h"
#include "common/content/made.h"
#include "common/content/rig.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::monsters::Body Skeleton(
    const nanommo::Content& content,
    const std::vector<std::pair<std::string, uint32_t>>& pieces) {
  nanommo::monsters::Body body = content.monsters.bodies.at("skeleton");
  body.clear_pieces();
  body.set_falls_apart(false);
  for (const auto& [bone, health] : pieces) {
    nanommo::monsters::Piece& piece = *body.add_pieces();
    piece.set_bone(bone);
    piece.set_health(health);
  }
  return body;
}

}  // namespace

TEST(Content, ReadsTheGamesContent) {
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok()) << content.status();

  const nanommo::items::Item& sword =
      content->items.by_id.at(content->items.starting.front().item());
  EXPECT_EQ(sword.name(), "Sword");
  EXPECT_GT(sword.weapon().damage(), 0u);
  EXPECT_EQ(sword.equip().slot(), nanommo::items::SLOT_MAIN_HAND);
  EXPECT_TRUE(sword.look().has_sword());
  EXPECT_TRUE(
      std::ranges::any_of(content->items.starting, [&](const auto& kit) {
        return content->items.by_id.at(kit.item()).use().heal() > 0;
      }));
  EXPECT_TRUE(std::ranges::any_of(content->items.by_id, [](const auto& item) {
    return nanommo::StackSize(item.second) > 1;
  }));
  EXPECT_TRUE(std::ranges::any_of(content->items.by_id, [](const auto& item) {
    return !item.second.rolls().empty();
  }));
  EXPECT_FALSE(content->figures.body().empty());
  const nanommo::monsters::Kind& skeleton = content->monsters.kinds.at(1);
  EXPECT_EQ(skeleton.name(), "Skeleton");
  EXPECT_GT(skeleton.gold().max(), 0u);
  EXPECT_FALSE(content->monsters.spawns.empty());
  EXPECT_TRUE(std::ranges::any_of(content->npcs.kinds, [](const auto& kind) {
    return kind.second.talks();
  }));
  EXPECT_TRUE(std::ranges::any_of(content->skills.by_id, [](const auto& skill) {
    return skill.second.level() == 1;
  }));
  EXPECT_FALSE(content->skills.starting.empty());
  EXPECT_TRUE(std::ranges::any_of(content->npcs.kinds, [](const auto& kind) {
    return !kind.second.teaches().empty();
  }));
  const nanommo::quests::Quest& webs = content->quests.at(1);
  EXPECT_EQ(content->npcs.kinds.at(webs.giver()).name(), "Guard");
  EXPECT_EQ(content->monsters.kinds.at(webs.kill().monster()).name(), "Spider");
  EXPECT_GT(webs.kill().count(), 0u);
  const nanommo::recipes::Recipe& bind = content->recipes.at(2);
  EXPECT_EQ(content->items.by_id.at(bind.inputs(0).item()).name(), "Sword");
  EXPECT_EQ(content->items.by_id.at(bind.inputs(1).item()).name(), "Bone");
  EXPECT_EQ(content->items.by_id.at(bind.output().item()).name(), "Bone Sword");
  ASSERT_EQ(content->factions.size(), 3u);
  const nanommo::factions::Faction& concordia = content->factions.at(1);
  EXPECT_EQ(concordia.name(), "Concordia");
  EXPECT_EQ(content->npcs.kinds.at(concordia.herald()).name(),
            "Herald of Concordia");
  for (const auto& [id, faction] : content->factions) {
    EXPECT_TRUE(std::ranges::any_of(content->npcs.spawns,
                                    [&](const nanommo::npcs::Spawn& spawn) {
                                      return spawn.kind() == faction.herald() &&
                                             spawn.land() == "Meadows";
                                    }))
        << faction.name();
    EXPECT_EQ(nanommo::HeraldOf(content->factions, faction.herald()), &faction);
  }
  EXPECT_EQ(nanommo::HeraldOf(content->factions, 1), nullptr);
  ASSERT_EQ(content->campus.openings_size(), 1);
  EXPECT_EQ(content->campus.openings(0).hour(), 19u);
  EXPECT_EQ(content->campus.minutes(), 30u);
  for (const auto& [id, faction] : content->factions) {
    EXPECT_TRUE(nanommo::BaseOf(content->campus, id).has_value())
        << faction.name();
  }
}

TEST(Content, RefusesAPresetPastTheEndOfItsLists) {
  const std::string lists =
      "skins: 1 skins: 2 hair_colors: 1 hairs { name: \"Bald\" }\n";
  EXPECT_TRUE(nanommo::ParseFigures(lists + "presets { skin: 1 }").ok());
  for (const char* wrong : {"skin: 2", "hair_color: 1", "hair: 1", "eyes: 1",
                            "eye_lines: 1", "mouth: 1"}) {
    const absl::Status refused =
        nanommo::ParseFigures(lists + "presets { " + wrong + " }").status();
    EXPECT_TRUE(absl::StrContains(refused.message(), "a preset")) << wrong;
  }
}

TEST(Content, HashesTheGuildFoundingPrice) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  EXPECT_GT(content.guilds.founding_gold(), 0u);
  content.guilds.set_founding_gold(content.guilds.founding_gold() + 1);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, HashesTheChanceOfACriticalHit) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  EXPECT_GT(content.combat.critical().chance(), 0u);
  content.combat.mutable_critical()->set_chance(0);
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, LeavesTheRecoveryOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  EXPECT_GT(content.combat.recovery().full_s(), 0u);
  content.combat.clear_recovery();
  EXPECT_EQ(nanommo::ClientHash(content), hash);
}

TEST(Content, HashesWhatTheClientsRead) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);

  content.items.by_id.at(1).mutable_weapon()->set_damage(1000);
  content.skills.by_id.at(1).mutable_effect()->set_damage(1000);
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  content.items.by_id.at(1).mutable_look()->set_length(2.0f);
  EXPECT_NE(nanommo::ClientHash(content), hash);

  nanommo::Content winter = *nanommo::ReadContent(NANOMMO_CONTENT);
  winter.world.mutable_biomes(0)->mutable_winter()->set_crowns(0.1f);
  winter.world.mutable_biomes(0)->clear_hues();
  EXPECT_EQ(nanommo::ClientHash(winter), hash);

  nanommo::Content stronger = *nanommo::ReadContent(NANOMMO_CONTENT);
  stronger.items.by_id.at(4).mutable_equip()->mutable_modifiers(0)->set_amount(
      9);
  EXPECT_NE(nanommo::ClientHash(stronger), hash);

  nanommo::Content quests = *nanommo::ReadContent(NANOMMO_CONTENT);
  quests.quests.at(1).set_experience(1000);
  EXPECT_NE(nanommo::ClientHash(quests), hash);
  nanommo::Content recipes = *nanommo::ReadContent(NANOMMO_CONTENT);
  recipes.recipes.at(2).set_seconds(9);
  EXPECT_NE(nanommo::ClientHash(recipes), hash);

  nanommo::Content slam = *nanommo::ReadContent(NANOMMO_CONTENT);
  slam.monsters.kinds.at(2).mutable_skills(0)->set_damage(1000);
  EXPECT_EQ(nanommo::ClientHash(slam), hash);
  slam.monsters.kinds.at(2).mutable_skills(0)->set_size(9.0f);
  EXPECT_NE(nanommo::ClientHash(slam), hash);

  nanommo::Content boss = *nanommo::ReadContent(NANOMMO_CONTENT);
  boss.monsters.kinds.at(4).mutable_phases(1)->add_skills(1);
  EXPECT_EQ(nanommo::ClientHash(boss), hash);
  boss.monsters.kinds.at(4).mutable_phases(1)->set_health(50);
  EXPECT_NE(nanommo::ClientHash(boss), hash);

  nanommo::Content rig = *nanommo::ReadContent(NANOMMO_CONTENT);
  rig.rig.mutable_walk()->set_cycle_ms(900);
  EXPECT_NE(nanommo::ClientHash(rig), hash);
  nanommo::Content idles = *nanommo::ReadContent(NANOMMO_CONTENT);
  idles.rig.clear_idles();
  idles.rig.clear_idle();
  idles.rig.mutable_walk()->clear_armed();
  idles.rig.mutable_run()->clear_armed();
  idles.monsters.bodies.at("skeleton").clear_idles();
  idles.monsters.rigs.at("horse").clear_idles();
  EXPECT_EQ(nanommo::ClientHash(idles), hash);
  idles.monsters.rigs.at("horse").mutable_walk()->set_cycle_ms(2000);
  EXPECT_NE(nanommo::ClientHash(idles), hash);
  nanommo::Content presets = *nanommo::ReadContent(NANOMMO_CONTENT);
  presets.figures.mutable_presets(0)->set_hair(1);
  EXPECT_EQ(nanommo::ClientHash(presets), hash);
  nanommo::Content cat = *nanommo::ReadContent(NANOMMO_CONTENT);
  cat.monsters.kinds.at(10).mutable_fight()->set_run_speed(5.0f);
  EXPECT_EQ(nanommo::ClientHash(cat), hash);
  cat.monsters.rigs.at("cat").mutable_walk()->set_cycle_ms(800);
  EXPECT_NE(nanommo::ClientHash(cat), hash);
  nanommo::Content body = *nanommo::ReadContent(NANOMMO_CONTENT);
  body.monsters.bodies.at("cat").mutable_parts(0)->set_color(0x000000FF);
  EXPECT_NE(nanommo::ClientHash(body), hash);

  nanommo::Content factions = *nanommo::ReadContent(NANOMMO_CONTENT);
  factions.factions.at(1).set_color(0x00FF00FF);
  EXPECT_NE(nanommo::ClientHash(factions), hash);

  nanommo::Content campus = *nanommo::ReadContent(NANOMMO_CONTENT);
  campus.campus.mutable_openings(0)->set_hour(20);
  EXPECT_NE(nanommo::ClientHash(campus), hash);
}

TEST(Content, LeavesTheSkillsMovesAndArtOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  ASSERT_FALSE(content.skills.by_id.at(5).look().art().empty());
  ASSERT_FALSE(content.skills.parts.at(1).look().art().empty());

  content.skills.by_id.at(5).mutable_look()->clear_art();
  content.skills.parts.at(1).mutable_look()->clear_art();
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  ASSERT_FALSE(content.skills.by_id.at(24).look().variants().empty());
  content.skills.by_id.at(24).mutable_look()->clear_move();
  content.skills.by_id.at(24).mutable_look()->clear_variants();
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  content.skills.by_id.at(5).mutable_look()->clear_fx();
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, LeavesTheGirthOfAnAnimalOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  content.npcs.kinds.at(13).mutable_look()->clear_girth();
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  content.npcs.kinds.at(13).mutable_look()->set_height(0.7f);
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, LeavesTheSongsAndTheTimeOfADungeonOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);

  content.world.add_war_songs("march");
  content.world.mutable_lands(0)->clear_songs();
  content.world.mutable_lands(0)->add_lobby_songs("march");
  content.world.mutable_lands(2)->set_open_s(60);

  EXPECT_EQ(nanommo::ClientHash(content), hash);
}

TEST(Content, HashesTheMovesOfMadeSkillsWithoutTheirCuts) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  std::map<uint32_t, nanommo::skills::Beat> beats =
      content.skills.made->beats();
  const auto made =
      [&content](std::map<uint32_t, nanommo::skills::Beat> changed) {
        return std::make_shared<const nanommo::MadeSkills>(
            std::move(changed), content.skills.parts);
      };

  beats.at(1).mutable_cut()->mutable_blows(0)->set_damage(99);
  content.skills.made = made(beats);
  EXPECT_EQ(nanommo::ClientHash(content), hash);

  beats.at(1).set_level(2);
  content.skills.made = made(beats);
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, LeavesTheMaterialsOfMonstersOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);

  content.monsters.bodies.at("horse").set_material(nanommo::monsters::STONE);
  content.monsters.kinds.at(10).mutable_look()->set_material(
      nanommo::monsters::PLATE);

  EXPECT_EQ(nanommo::ClientHash(content), hash);
}

TEST(Content, TakesTheMaterialOfALookOverThatOfItsBody) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::monsters::Kind& skeleton = content.monsters.kinds.at(1);
  EXPECT_EQ(nanommo::MaterialOf(content.monsters, skeleton),
            nanommo::monsters::BONE);

  skeleton.mutable_look()->set_material(nanommo::monsters::FLESH);
  EXPECT_EQ(nanommo::MaterialOf(content.monsters, skeleton),
            nanommo::monsters::FLESH);

  skeleton.mutable_look()->clear_material();
  skeleton.mutable_look()->clear_body();
  EXPECT_EQ(nanommo::MaterialOf(content.monsters, skeleton),
            nanommo::monsters::FLESH);
}

TEST(Content, DrawsAnArtForAllThatASkillIsHeardBy) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (const auto* skills : {&content.skills.by_id, &content.skills.designs}) {
    for (const auto& [id, skill] : *skills) {
      const bool fishes = id == content.skills.fishing.cast() ||
                          id == content.skills.fishing.bite() ||
                          id == content.skills.fishing.reel();
      EXPECT_TRUE(fishes || skill.look().fx().empty() ||
                  !skill.look().art().empty())
          << skill.name();
    }
  }
}

TEST(Content, LeavesABodysPiecesOutOfTheHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::monsters::Body& skeleton = content.monsters.bodies.at("skeleton");
  skeleton = Skeleton(content, {});
  const uint64_t hash = nanommo::ClientHash(content);

  skeleton = Skeleton(content, {{"Head", 15}, {"LeftForeArm", 70}});
  skeleton.set_falls_apart(true);
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  skeleton.mutable_parts(0)->set_color(0x000000FF);
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, TakesAPieceThatComesOffBeforeTheOneItHangsFrom) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckPieces(
                  Skeleton(content,
                           {{"LeftForeArm", 70}, {"LeftArm", 40}, {"Head", 1}}),
                  content.rig)
                  .ok());
  EXPECT_EQ(nanommo::CheckPieces(
                Skeleton(content, {{"LeftForeArm", 40}, {"LeftArm", 40}}),
                content.rig)
                .message(),
            "the body \"skeleton\"'s piece \"LeftForeArm\" comes off at 40%, "
            "after \"LeftArm\" has taken it along at 40%");
  EXPECT_EQ(
      nanommo::CheckPieces(
          Skeleton(content, {{"LeftHand", 30}, {"LeftArm", 60}}), content.rig)
          .message(),
      "the body \"skeleton\"'s piece \"LeftHand\" comes off at 30%, after "
      "\"LeftArm\" has taken it along at 60%");
}

TEST(Content, RefusesAPieceThatIsntAPartOfTheBodyOnItsRig) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(
      nanommo::CheckPieces(Skeleton(content, {{"Head", 15}}), content.rig)
          .ok());
  EXPECT_EQ(
      nanommo::CheckPieces(Skeleton(content, {{"Tail", 15}}), content.rig)
          .message(),
      "the body \"skeleton\"'s piece \"Tail\" is on a joint its rig doesn't "
      "have");
  EXPECT_EQ(
      nanommo::CheckPieces(Skeleton(content, {{"Hips", 15}}), content.rig)
          .message(),
      "the body \"skeleton\"'s piece \"Hips\" is the joint that carries the "
      "rest");
  nanommo::monsters::Body headless = Skeleton(content, {{"Head", 15}});
  const auto on_the_head = std::ranges::remove_if(
      *headless.mutable_parts(),
      [](const nanommo::figures::Part& part) { return part.bone() == "Head"; });
  headless.mutable_parts()->erase(on_the_head.begin(), on_the_head.end());
  EXPECT_EQ(nanommo::CheckPieces(headless, content.rig).message(),
            "the body \"skeleton\"'s piece \"Head\" takes no part of the body "
            "with it");
}

TEST(Content, RefusesAPieceWhosePartsAllComeOffWithAnother) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto without_the_upper_arm = [](nanommo::monsters::Body body) {
    const auto on_it = std::ranges::remove_if(
        *body.mutable_parts(), [](const nanommo::figures::Part& part) {
          return part.bone() == "LeftArm";
        });
    body.mutable_parts()->erase(on_it.begin(), on_it.end());
    return body;
  };

  EXPECT_TRUE(nanommo::CheckPieces(
                  without_the_upper_arm(Skeleton(content, {{"LeftArm", 40}})),
                  content.rig)
                  .ok());
  EXPECT_EQ(nanommo::CheckPieces(
                without_the_upper_arm(
                    Skeleton(content, {{"LeftForeArm", 70}, {"LeftArm", 40}})),
                content.rig)
                .message(),
            "the body \"skeleton\"'s piece \"LeftArm\" takes no part of the "
            "body with it");
}

TEST(Content, RefusesAPieceThatComesOffAtFullHealthOrAtNone) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (const uint32_t health : {1u, 99u}) {
    EXPECT_TRUE(
        nanommo::CheckPieces(Skeleton(content, {{"Head", health}}), content.rig)
            .ok())
        << health;
  }
  for (const uint32_t health : {0u, 100u}) {
    EXPECT_EQ(
        nanommo::CheckPieces(Skeleton(content, {{"Head", health}}), content.rig)
            .message(),
        absl::StrCat("the body \"skeleton\"'s piece \"Head\" comes off at ",
                     health, "% of its health, which has to be from 1 to 99"));
  }
}

TEST(Content, RefusesTwoPiecesOnOneBone) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(
      nanommo::CheckPieces(Skeleton(content, {{"Head", 15}, {"LeftArm", 40}}),
                           content.rig)
          .ok());
  EXPECT_EQ(nanommo::CheckPieces(
                Skeleton(content, {{"Head", 15}, {"Head", 40}}), content.rig)
                .message(),
            "the body \"skeleton\" has two pieces on \"Head\"");
}

TEST(Content, RefusesPiecesOffABodyUnderOneSkin) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::monsters::Body skinned = Skeleton(content, {{"Head", 15}});
  ASSERT_TRUE(nanommo::CheckPieces(skinned, content.rig).ok());
  skinned.set_blend(0.04f);
  EXPECT_EQ(nanommo::CheckPieces(skinned, content.rig).message(),
            "the body \"skeleton\" has one skin over its parts, which no piece "
            "comes off");
}

TEST(Content, RefusesABodyThatFallsApartWithoutPieces) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::monsters::Body whole = Skeleton(content, {});
  ASSERT_TRUE(nanommo::CheckPieces(whole, content.rig).ok());
  whole.set_falls_apart(true);
  EXPECT_EQ(nanommo::CheckPieces(whole, content.rig).message(),
            "the body \"skeleton\" falls apart without pieces");
  nanommo::monsters::Body pieced = Skeleton(content, {{"Head", 15}});
  pieced.set_falls_apart(true);
  EXPECT_TRUE(nanommo::CheckPieces(pieced, content.rig).ok());
}

TEST(Content, ChecksThePiecesOfEachBodyAgainstItsOwnRig) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(nanommo::CheckContent(content).ok());
  nanommo::monsters::Piece& tail =
      *content.monsters.bodies.at("cat").add_pieces();
  tail.set_bone("Tail1");
  tail.set_health(50);
  EXPECT_TRUE(nanommo::CheckContent(content).ok())
      << nanommo::CheckContent(content).message();
  tail.set_bone("LeftForeArm");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the body \"cat\"'s piece \"LeftForeArm\" is on a joint its rig "
            "doesn't have");
}

TEST(Content, ChecksTheTackOfAMountAgainstTheRigOfItsBody) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  constexpr uint32_t kChestnutHorse = 37;
  nanommo::figures::Part& strap =
      *content.items.by_id.at(kChestnutHorse).mutable_mount()->add_tack();
  strap = content.items.by_id.at(kChestnutHorse).mount().tack(0);
  strap.set_bone("Neck2");
  EXPECT_TRUE(nanommo::CheckContent(content).ok())
      << nanommo::CheckContent(content).message();
  strap.set_bone("LeftForeArm");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the tack of the Chestnut Horse has a part on a joint LeftForeArm "
            "that isn't in the rig");
}

TEST(Content, HashesThePosesOfFishing) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  content.skills.fishing.set_bite(content.skills.fishing.wait());
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(Content, RefusesACatchOfAnItemTheItemsFileHasnt) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.world.mutable_biomes(0)->mutable_catches(0)->set_item(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the meadows biome catches an item 99 that isn't in the items "
            "file");
}

TEST(Content, RefusesFiguresThatDontAddUp) {
  constexpr char kArm[] =
      "body { shape: SHAPE_LIMB bone: \"LeftArm\" to: \"LeftForeArm\" "
      "start_radius: 0.06 end_radius: 0.05 }";
  EXPECT_TRUE(nanommo::ParseFigures(kArm).ok());
  EXPECT_EQ(nanommo::ParseFigures("body { shape: SHAPE_LIMB to: \"Head\" }")
                .status()
                .message(),
            "a part has no bone to move with");
  EXPECT_EQ(nanommo::ParseFigures("body { bone: \"Head\" }").status().message(),
            "a part on the Head has no shape");
  EXPECT_EQ(nanommo::ParseFigures("body { shape: SHAPE_LIMB bone: \"LeftArm\" "
                                  "to: \"LeftForeArm\" start_radius: 0.06 }")
                .status()
                .message(),
            "a limb on the LeftArm needs an end, and a radius at each");
  EXPECT_TRUE(nanommo::ParseFigures("body { shape: SHAPE_BALL bone: \"Head\" "
                                    "size { x: 0.2 y: 0.2 z: 0.2 } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseFigures("body { shape: SHAPE_BALL bone: \"Head\" "
                                  "size { x: 0.2 y: 0.2 } }")
                .status()
                .message(),
            "a ball on the Head needs a size each way");
  EXPECT_TRUE(nanommo::ParseFigures("body { shape: SHAPE_SKULL bone: \"Head\" "
                                    "size { x: 0.1 y: 0.1 z: 0.1 } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseFigures("body { shape: SHAPE_SKULL bone: \"Head\" "
                                  "size { x: 0.1 y: 0.1 } }")
                .status()
                .code(),
            absl::StatusCode::kInvalidArgument);
  EXPECT_TRUE(nanommo::ParseFigures("hairs { parts { shape: SHAPE_BALL "
                                    "bone: \"Head\" size { x: 0.2 y: 0.1 "
                                    "z: 0.2 } } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseFigures("hairs { parts { shape: SHAPE_BALL "
                                  "bone: \"Head\" size { x: 0.2 y: 0.1 } } }")
                .status()
                .message(),
            "a way to wear the hair: a ball on the Head needs a size each way");
}

TEST(Content, RefusesAShellThatDoesntAddUp) {
  const auto message = [](std::string_view shell) {
    return std::string(
        nanommo::ParseFigures(
            absl::StrCat("body { shape: SHAPE_SHELL bone: \"Hips\" shell { ",
                         shell, " } }"))
            .status()
            .message());
  };
  constexpr std::string_view kTube =
      "rings { width: 0.2 } rings { at { y: -0.2 } width: 0.2 } ";
  EXPECT_EQ(message(kTube), "");
  EXPECT_EQ(message("rings { width: 0.2 }"),
            "a shell on the Hips needs two rings");
  EXPECT_EQ(message("rings { width: 0.2 } rings { depth: 0.2 }"),
            "a shell on the Hips has a ring without a width");
  EXPECT_EQ(message("rings { width: 0.2 share: 0.5 with: \"Spine\" } "
                    "rings { at { y: -0.2 } width: 0.2 }"),
            "");
  EXPECT_EQ(message("rings { width: 0.2 share: 0.5 } "
                    "rings { at { y: -0.2 } width: 0.2 }"),
            "a shell on the Hips shares a ring with no joint, or by more than "
            "all of it");
  EXPECT_EQ(message(absl::StrCat(kTube, "straps { to_ring: 1 width: 0.02 }")),
            "");
  EXPECT_EQ(message(absl::StrCat(kTube, "straps { to_ring: 2 width: 0.02 }")),
            "a shell on the Hips has a strap past its rings");
  EXPECT_EQ(message(absl::StrCat(kTube, "straps { to_ring: 1 studs: 3 }")), "");
  EXPECT_EQ(message(absl::StrCat(kTube, "straps { to_ring: 1 }")),
            "a shell on the Hips has a strap without a width");
}

TEST(Content, UnfoldsAMirroredShellOntoTheRight) {
  const nanommo::figures::Figures figures = *nanommo::ParseFigures(
      "body { shape: SHAPE_SHELL bone: \"LeftArm\" mirrored: true shell { "
      "facing { x: 1 y: 1 } "
      "rings { at { x: 0.1 } width: 0.1 with: \"LeftForeArm\" share: 0.5 } "
      "rings { bone: \"LeftHand\" width: 0.1 } } }");

  const nanommo::figures::Shell right =
      nanommo::Unfold(figures.body()).at(1).shell();

  EXPECT_FLOAT_EQ(right.facing().x(), -1.0f);
  EXPECT_FLOAT_EQ(right.facing().y(), 1.0f);
  EXPECT_FLOAT_EQ(right.rings(0).at().x(), -0.1f);
  EXPECT_EQ(right.rings(0).bone(), "");
  EXPECT_EQ(right.rings(0).with(), "RightForeArm");
  EXPECT_EQ(right.rings(1).bone(), "RightHand");
}

TEST(Content, RefusesASheetThatDoesntAddUp) {
  const auto message = [](std::string_view sheet) {
    return std::string(
        nanommo::ParseFigures(
            absl::StrCat("body { shape: SHAPE_SHEET bone: \"Hips\" sheet { ",
                         sheet, " } }"))
            .status()
            .message());
  };
  constexpr std::string_view kFacet =
      "facets { corners {} corners { x: 1 } corners { y: 1 } } ";
  EXPECT_EQ(message(kFacet), "");
  EXPECT_EQ(message(""), "a sheet on the Hips has no facets");
  EXPECT_EQ(message("facets { corners {} corners { x: 1 } }"),
            "a sheet on the Hips has a facet with fewer than three corners");
  EXPECT_EQ(message(absl::StrCat(kFacet, "ink: 1 spacing: 0.2 line: 0.1")), "");
  EXPECT_EQ(message(absl::StrCat(kFacet, "sheer: 1")), "");
  EXPECT_EQ(message(absl::StrCat(kFacet, "sheer: 1.1")),
            "a sheet on the Hips has a sheer outside of 0 to 1");
  EXPECT_EQ(message(absl::StrCat(kFacet, "ink: 1 spacing: 0.2 line: 0.2")),
            "a sheet on the Hips has lines without a width, or wider than "
            "their spacing");
  EXPECT_EQ(message(absl::StrCat(kFacet, "ink: 1 spacing: 0.2")),
            "a sheet on the Hips has lines without a width, or wider than "
            "their spacing");
}

TEST(Content, RefusesARowOfFeathersThatDoesntAddUp) {
  const auto message = [](std::string_view plumes) {
    return std::string(
        nanommo::ParseFigures(
            absl::StrCat("body { shape: SHAPE_PLUMES bone: \"Hips\" plumes { ",
                         plumes, " } }"))
            .status()
            .message());
  };
  constexpr std::string_view kRoots =
      "roots { tip { z: -1 } width: 0.2 } "
      "roots { at { x: 1 } tip { z: -1 } width: 0.2 } ";
  constexpr std::string_view kUp = "up { y: 1 } ";
  EXPECT_EQ(message(absl::StrCat(kRoots, kUp, "count: 5")), "");
  EXPECT_EQ(message(absl::StrCat(kRoots, kUp)),
            "a row of feathers on the Hips needs two roots and a count");
  EXPECT_EQ(message(absl::StrCat(kUp, "count: 5 roots { tip { z: -1 } }")),
            "a row of feathers on the Hips needs two roots and a count");
  EXPECT_EQ(message(absl::StrCat(kRoots, "count: 5")),
            "a row of feathers on the Hips has no upper side");
  EXPECT_EQ(message(absl::StrCat(kRoots, kUp, "count: 5 roots { width: 1 }")),
            "a row of feathers on the Hips has a root without a tip or a "
            "width");
  EXPECT_EQ(message(absl::StrCat(kRoots, kUp, "count: 5 sheer: 1.1")),
            "a row of feathers on the Hips has a sheer outside of 0 to 1");
}

TEST(Content, RefusesWingsThatDontAddUp) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::rig::Rig& winged = content.monsters.rigs.at("griffin");
  const auto message = [&](auto change) {
    nanommo::rig::Rig rig = winged;
    change(*rig.mutable_wings());
    return std::string(nanommo::CheckRig(rig).message());
  };
  using nanommo::rig::Wings;
  EXPECT_EQ(message([](Wings&) {}), "");
  EXPECT_EQ(message([](Wings& wings) { wings.mutable_arm()->RemoveLast(); }),
            "the wings need a shoulder, an elbow, a wrist and a tip");
  EXPECT_EQ(message([](Wings& wings) {
              wings.mutable_feathers(0)->set_joint("LeftFin");
            }),
            "the wings have a joint LeftFin the rig doesn't have");
  EXPECT_EQ(message([](Wings& wings) {
              wings.mutable_feathers(0)->set_joint("Head");
            }),
            "the wings have a joint Head that doesn't hang from the arm");
  EXPECT_EQ(message([](Wings& wings) { wings.mutable_beat(1)->set_at(1.0f); }),
            "the wings have a beat that isn't in order from 0 to under 1");
}

TEST(Content, UnfoldsAMirroredSheetWithItsFrontOutward) {
  const nanommo::figures::Figures figures = *nanommo::ParseFigures(
      "body { shape: SHAPE_SHEET bone: \"LeftArm\" mirrored: true sheet { "
      "facets { corners { x: 1 } corners { x: 2 } corners { x: 2 y: 1 } "
      "corners { x: 1 y: 1 } } } }");
  const std::vector<nanommo::figures::Part> parts =
      nanommo::Unfold(figures.body());
  ASSERT_EQ(parts.size(), 2u);
  EXPECT_EQ(parts[1].bone(), "RightArm");
  const auto area = [](const nanommo::figures::Facet& facet) {
    float twice = 0.0f;
    for (int k = 0; k < facet.corners_size(); ++k) {
      const nanommo::figures::Offset& a = facet.corners(k);
      const nanommo::figures::Offset& b =
          facet.corners((k + 1) % facet.corners_size());
      twice += a.x() * b.y() - b.x() * a.y();
    }
    return twice / 2.0f;
  };
  const nanommo::figures::Facet& right = parts[1].sheet().facets(0);
  EXPECT_FLOAT_EQ(area(parts[0].sheet().facets(0)), 1.0f);
  EXPECT_FLOAT_EQ(area(right), 1.0f);
  EXPECT_FLOAT_EQ(right.corners(0).x(), -2.0f);
  EXPECT_FLOAT_EQ(right.corners(1).x(), -1.0f);
}

TEST(Content, PicksEachPlayersFeaturesFromTheFigures) {
  const nanommo::figures::Figures figures = *nanommo::ParseFigures(
      "skins: 0xF1C49CFF skins: 0x80543AFF hair_colors: 0x1C181AFF "
      "hairs {} hairs {} hairs {}");

  std::set<uint32_t> skins;
  std::set<int> hairs;
  for (uint32_t id = 1; id <= 8; ++id) {
    const nanommo::Features features = nanommo::FeaturesOf(figures, id);
    skins.insert(features.skin);
    hairs.insert(features.hair);
    EXPECT_EQ(features.hair_color, 0x1C181AFFu);
  }
  EXPECT_EQ(skins, (std::set<uint32_t>{0xF1C49CFF, 0x80543AFF}));
  EXPECT_EQ(hairs, (std::set<int>{0, 1, 2}));

  const nanommo::Features none = nanommo::FeaturesOf({}, 1);
  EXPECT_EQ(none.skin, 0xFFFFFFFFu);
  EXPECT_EQ(none.hair, -1);
}

TEST(Content, PicksAFaceWithAMouthByIdUnlessItWasChosen) {
  const nanommo::figures::Figures figures =
      nanommo::ReadContent(NANOMMO_CONTENT)->figures;
  std::set<nanommo::FacePick> picks;
  for (uint32_t id = 100; id < 124; ++id) {
    const nanommo::FacePick pick = nanommo::FaceOf(figures, {}, id);
    EXPECT_FALSE(figures.mouths(pick.mouth).outline().empty()) << id;
    picks.insert(pick);
  }
  EXPECT_EQ(picks.size(), 18u);

  const nanommo::Features chosen{.eyes = 1, .eye_lines = 1, .mouth = 2};
  EXPECT_EQ(nanommo::FaceOf(figures, chosen, 7),
            (nanommo::FacePick{.eyes = 1, .lines = 1, .mouth = 2}));
  const nanommo::Features blank{.mouth = 0};
  EXPECT_EQ(nanommo::FaceOf(figures, blank, 7).mouth, 0);
  const nanommo::Features past{.eyes = 255, .eye_lines = 255, .mouth = 255};
  EXPECT_EQ(nanommo::FaceOf(figures, past, 7),
            (nanommo::FacePick{.eyes = 0, .lines = 1, .mouth = 3}));
  EXPECT_EQ(nanommo::FaceOf({}, chosen, 7), nanommo::FacePick{});
}

TEST(Content, RefusesEyesThatCantBeDrawn) {
  const std::string square =
      "outline { x: -1 y: 1 } outline { x: 1 y: 1 } outline { x: 1 y: -1 } ";
  EXPECT_TRUE(
      nanommo::ParseFigures("eyes { " + square + "outline { x: -1 y: -1 } }")
          .ok());
  EXPECT_FALSE(
      nanommo::ParseFigures("eyes { " + square + "outline { x: 0.5 y: 0.5 } }")
          .ok());
  EXPECT_FALSE(nanommo::ParseFigures("eyes { outline { x: 1 } }").ok());
  EXPECT_FALSE(nanommo::ParseFigures("eyes { outline { x: 1 y: 1 } "
                                     "outline { x: -1 y: 1 } outline {} }")
                   .ok());
}

TEST(Content, RefusesAMouthThatCantBeDrawnAndTakesNone) {
  EXPECT_TRUE(nanommo::ParseFigures("mouths {}").ok());
  EXPECT_FALSE(nanommo::ParseFigures("mouths { outline { x: 1 } }").ok());
  EXPECT_FALSE(nanommo::ParseFigures("mouths { outline { x: 1 y: 1 } "
                                     "outline { x: -1 y: 1 } outline {} }")
                   .ok());
}

TEST(Content, UnfoldsMirroredPartsOntoTheRight) {
  const nanommo::figures::Figures figures = *nanommo::ParseFigures(
      "body { shape: SHAPE_BALL bone: \"LeftHand\" from_offset { x: 0.04 } "
      "size { x: 0.07 y: 0.07 z: 0.07 } mirrored: true } "
      "body { shape: SHAPE_BALL bone: \"Head\" "
      "size { x: 0.2 y: 0.2 z: 0.2 } }");

  const std::vector<nanommo::figures::Part> parts =
      nanommo::Unfold(figures.body());

  ASSERT_EQ(parts.size(), 3u);
  EXPECT_EQ(parts[0].bone(), "LeftHand");
  EXPECT_EQ(parts[1].bone(), "RightHand");
  EXPECT_FLOAT_EQ(parts[1].from_offset().x(), -0.04f);
  EXPECT_EQ(parts[2].bone(), "Head");
}

TEST(Content, RefusesRigsThatDontAddUp) {
  constexpr char kLegs[] =
      "joints { name: \"Hips\" at { y: 1 } } "
      "joints { name: \"LeftUpLeg\" parent: \"Hips\" "
      "at { x: 0.1 y: 0.95 } mirrored: true } "
      "joints { name: \"LeftLeg\" parent: \"LeftUpLeg\" "
      "at { x: 0.1 y: 0.5 } mirrored: true } "
      "joints { name: \"LeftFoot\" parent: \"LeftLeg\" "
      "at { x: 0.1 y: 0.08 } mirrored: true } "
      "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" ankle: \"LeftFoot\" "
      "mirrored: true } ";
  constexpr char kWalk[] = "walk { speed: 1.8 cycle_ms: 1000 stance: 0.6 } ";
  constexpr char kRun[] = "run { speed: 3.1 cycle_ms: 750 stance: 0.4 } ";
  EXPECT_TRUE(nanommo::ParseRig(absl::StrCat(kLegs, kWalk, kRun)).ok());
  auto refused = [&](const std::string& text) {
    return std::string(nanommo::ParseRig(text).status().message());
  };
  EXPECT_EQ(refused(absl::StrCat("joints { name: \"LeftUpLeg\" parent: "
                                 "\"Hips\" } joints { name: \"Hips\" } ",
                                 kWalk, kRun)),
            "the LeftUpLeg hangs from a joint that isn't before it");
  EXPECT_EQ(
      refused(absl::StrCat(kLegs, "joints { name: \"Tail\" } ", kWalk, kRun)),
      "the Tail hangs from a joint that isn't before it");
  EXPECT_EQ(refused(absl::StrCat(kLegs,
                                 "joints { name: \"RightUpLeg\" parent: "
                                 "\"Hips\" } ",
                                 kWalk, kRun)),
            "there are two joints called RightUpLeg");
  EXPECT_EQ(refused(absl::StrCat(kLegs,
                                 "builds { shifts { joint: \"LeftArm\" "
                                 "by { x: 0.03 } } } ",
                                 kWalk, kRun)),
            "a build moves a joint LeftArm the rig doesn't have");
  EXPECT_TRUE(
      nanommo::ParseRig(absl::StrCat(kLegs,
                                     "builds { shifts { joint: "
                                     "\"RightUpLeg\" by { x: 0.01 } } }",
                                     kWalk, kRun))
          .ok());
  EXPECT_EQ(refused(absl::StrCat(
                kLegs, "walk { speed: 1.8 cycle_ms: 1000 stance: 1 } ", kRun)),
            "the walk's feet are down for none of its cycle, or all of it");
  EXPECT_EQ(
      refused(absl::StrCat(kLegs, kWalk, "run { cycle_ms: 750 stance: 0.4 }")),
      "the run needs a speed and a cycle");
  EXPECT_EQ(refused(absl::StrCat(kLegs, kWalk, kRun,
                                 "idle { keys { at_ms: 500 } "
                                 "keys { at_ms: 100 } }")),
            "the idle goes back in time");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.items.by_id.at(10).mutable_look()->mutable_parts(1)->set_to(
      "LeftToes");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Plain Shoes has a part on a joint LeftToes that isn't in the "
            "rig");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  auto& coat = *content.items.by_id.at(40).mutable_look()->mutable_parts();
  const auto shell =
      std::ranges::find_if(coat, &nanommo::figures::Part::has_shell);
  ASSERT_NE(shell, coat.end());
  shell->mutable_shell()->mutable_rings(0)->set_bone("Collar");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Black Leather Coat has a part on a joint Collar that isn't in "
            "the rig");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.items.by_id.at(50).mutable_look()->mutable_hood(0)->set_bone("Cowl");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the hood of the Black Hooded Jacket has a part on a joint Cowl "
            "that isn't in the rig");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.figures.mutable_body(0)->set_bone("Tail");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the body has a part on a joint Tail that isn't in the rig");
}

TEST(Content, BuildsEachOfTheRigsBuilds) {
  const nanommo::rig::Rig rig = *nanommo::ParseRig(
      "joints { name: \"Hips\" at { y: 1 } } "
      "joints { name: \"LeftArm\" parent: \"Hips\" at { x: 0.2 y: 1.4 } "
      "mirrored: true } "
      "joints { name: \"LeftHand\" parent: \"LeftArm\" "
      "at { x: 0.7 y: 1.4 } mirrored: true } "
      "joints { name: \"LeftUpLeg\" parent: \"Hips\" at { x: 0.1 y: 0.95 } "
      "} "
      "joints { name: \"LeftLeg\" parent: \"LeftUpLeg\" at { x: 0.1 y: 0.5 } "
      "} "
      "joints { name: \"LeftFoot\" parent: \"LeftLeg\" at { x: 0.1 y: 0.08 } "
      "} "
      "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" ankle: \"LeftFoot\" } "
      "builds {} "
      "builds { shifts { joint: \"LeftArm\" by { x: 0.03 } } } "
      "walk { speed: 1.8 cycle_ms: 1000 stance: 0.6 } "
      "run { speed: 3.1 cycle_ms: 750 stance: 0.4 }");

  const std::vector<nanommo::rig::Joint> joints = nanommo::Skeleton(rig, 0);
  ASSERT_EQ(joints.size(), 8u);
  EXPECT_EQ(joints[2].name(), "RightArm");
  EXPECT_EQ(joints[2].parent(), "Hips");
  EXPECT_EQ(joints[4].name(), "RightHand");
  EXPECT_EQ(joints[4].parent(), "RightArm");
  EXPECT_FLOAT_EQ(joints[4].at().x(), -0.7f);

  const std::vector<nanommo::rig::Joint> broad = nanommo::Skeleton(rig, 1);
  EXPECT_FLOAT_EQ(broad[0].at().x(), 0.0f);
  EXPECT_FLOAT_EQ(broad[1].at().x(), 0.23f);
  EXPECT_FLOAT_EQ(broad[2].at().x(), -0.23f);
  EXPECT_FLOAT_EQ(broad[3].at().x(), 0.73f);
  EXPECT_FLOAT_EQ(broad[4].at().x(), -0.73f);
}

TEST(Content, RefusesLegsThatDontAddUp) {
  constexpr char kJoints[] =
      "joints { name: \"Hips\" at { y: 1 } } "
      "joints { name: \"LeftUpLeg\" parent: \"Hips\" "
      "at { x: 0.1 y: 0.95 } mirrored: true } "
      "joints { name: \"LeftLeg\" parent: \"LeftUpLeg\" "
      "at { x: 0.1 y: 0.5 } mirrored: true } "
      "joints { name: \"LeftFoot\" parent: \"LeftLeg\" "
      "at { x: 0.1 y: 0.08 } mirrored: true } "
      "joints { name: \"LeftToeBase\" parent: \"LeftFoot\" "
      "at { x: 0.1 z: 0.08 } mirrored: true } "
      "joints { name: \"Tail\" parent: \"Hips\" at { y: 0.9 z: -0.1 } } ";
  constexpr char kLeg[] =
      "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" ankle: \"LeftFoot\" "
      "ball: \"LeftToeBase\" mirrored: true } ";
  constexpr char kGaits[] =
      "walk { speed: 1.8 cycle_ms: 1000 stance: 0.6 } "
      "run { speed: 3.1 cycle_ms: 750 stance: 0.4 } ";
  auto refused = [&](const std::string& text) {
    return std::string(nanommo::ParseRig(text).status().message());
  };
  const absl::StatusOr<nanommo::rig::Rig> rig =
      nanommo::ParseRig(absl::StrCat(kJoints, kLeg, kGaits));
  ASSERT_TRUE(rig.ok()) << rig.status();

  const std::vector<nanommo::rig::Leg> legs = nanommo::Legs(*rig);
  ASSERT_EQ(legs.size(), 2u);
  EXPECT_EQ(legs[1].hip(), "RightUpLeg");
  EXPECT_EQ(legs[1].ball(), "RightToeBase");
  EXPECT_EQ(legs[1].tip(), "");
  EXPECT_FLOAT_EQ(nanommo::HeightOf(*rig), 1.8f);

  EXPECT_EQ(refused(absl::StrCat(kJoints, kGaits)),
            "the rig has no legs to walk on");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" "
                                 "} ",
                                 kGaits)),
            "the leg from LeftUpLeg needs a hip, a knee and an ankle");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftWing\" knee: \"LeftLeg\" "
                                 "ankle: \"LeftFoot\" } ",
                                 kGaits)),
            "a leg is on a joint LeftWing the rig doesn't have");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftUpLeg\" knee: \"LeftShin\" "
                                 "ankle: \"LeftFoot\" } ",
                                 kGaits)),
            "the leg from LeftUpLeg has a joint LeftShin the rig doesn't have");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftUpLeg\" knee: \"LeftFoot\" "
                                 "ankle: \"LeftLeg\" } ",
                                 kGaits)),
            "the leg from LeftUpLeg has the LeftFoot, which doesn't hang from "
            "the LeftUpLeg");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" "
                                 "ankle: \"LeftFoot\" tip: \"LeftToeBase\" } ",
                                 kGaits)),
            "the leg from LeftUpLeg has the tip of its toes without a ball");
  EXPECT_TRUE(nanommo::ParseRig(absl::StrCat(kJoints, kLeg,
                                             "walk { speed: 1.8 cycle_ms: 1000 "
                                             "stance: 0.6 lands: [ 0, 0.5 ] } ",
                                             "run { speed: 3.1 cycle_ms: 750 "
                                             "stance: 0.4 }"))
                  .ok());
  EXPECT_EQ(refused(absl::StrCat(kJoints, kLeg,
                                 "walk { speed: 1.8 cycle_ms: 1000 "
                                 "stance: 0.6 lands: [ 0, 0.5, 0.25 ] } ",
                                 "run { speed: 3.1 cycle_ms: 750 "
                                 "stance: 0.4 }")),
            "the walk lands 3 legs, and the rig has 2");
  EXPECT_EQ(
      refused(absl::StrCat(kJoints, kLeg,
                           "walk { speed: 1.8 cycle_ms: 1000 "
                           "stance: 0.6 } ",
                           "run { speed: 3.1 cycle_ms: 750 "
                           "stance: 0.4 lands: [ 0, 1 ] }")),
      "the run lands a leg at 1 of its cycle, which is from 0 to under 1");
  EXPECT_TRUE(nanommo::ParseRig(absl::StrCat(kJoints, kLeg, kGaits,
                                             "idle { keys { at_ms: 100 "
                                             "turns { bone: \"Tail\" yaw: 10 "
                                             "} } }"))
                  .ok());
  EXPECT_EQ(refused(absl::StrCat(kJoints, kLeg, kGaits,
                                 "idle { keys { at_ms: 100 "
                                 "turns { bone: \"Tail2\" yaw: 10 } } }")),
            "the idle turns a bone Tail2 the rig doesn't have");
  EXPECT_EQ(refused(absl::StrCat(kJoints, kLeg,
                                 "walk { speed: 1.8 cycle_ms: 1000 "
                                 "stance: 0.6 move { keys { at_ms: 500 "
                                 "turns { bone: \"Wing\" pitch: 10 } } } } ",
                                 "run { speed: 3.1 cycle_ms: 750 "
                                 "stance: 0.4 }")),
            "the walk's move turns a bone Wing the rig doesn't have");
  EXPECT_EQ(refused(absl::StrCat(kJoints, kLeg, kGaits, "height: -1")),
            "the rig is -1 m tall");
  EXPECT_EQ(refused(absl::StrCat(kJoints,
                                 "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" "
                                 "ankle: \"LeftFoot\" bend {} } ",
                                 kGaits)),
            "the leg from LeftUpLeg bends its knee no way at all");
}

TEST(Content, RefusesSwimsThatJumpAsTheyLoop) {
  nanommo::rig::Rig rig = nanommo::ReadContent(NANOMMO_CONTENT)->rig;
  ASSERT_GT(rig.swim().keys_size(), 1);
  ASSERT_TRUE(nanommo::CheckRig(rig).ok());
  rig.mutable_swim()->mutable_keys()->RemoveLast();
  EXPECT_EQ(nanommo::CheckRig(rig).message(),
            "the swim doesn't end as it begins");
}

TEST(Content, RefusesCrawlsAndDivesThatJumpAsTheyLoop) {
  const nanommo::rig::Rig rig = nanommo::ReadContent(NANOMMO_CONTENT)->rig;
  ASSERT_TRUE(nanommo::CheckRig(rig).ok());
  nanommo::rig::Rig crawl = rig;
  crawl.mutable_crawl()->mutable_keys()->RemoveLast();
  EXPECT_EQ(nanommo::CheckRig(crawl).message(),
            "the crawl doesn't end as it begins");
  nanommo::rig::Rig dive = rig;
  dive.mutable_dive()->mutable_keys()->RemoveLast();
  EXPECT_EQ(nanommo::CheckRig(dive).message(),
            "the dive doesn't end as it begins");
}

TEST(Content, ReadsTheCatsRig) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);

  const nanommo::monsters::Kind& wildcat = content.monsters.kinds.at(10);
  EXPECT_EQ(wildcat.name(), "Wildcat");
  const nanommo::monsters::Body& body =
      content.monsters.bodies.at(wildcat.look().body());
  const nanommo::rig::Rig& cat = content.monsters.rigs.at(body.rig());
  EXPECT_FLOAT_EQ(nanommo::HeightOf(cat), 0.55f);
  const std::vector<nanommo::rig::Leg> legs = nanommo::Legs(cat);
  ASSERT_EQ(legs.size(), 4u);
  EXPECT_EQ(legs[0].hip(), "LeftHindUpLeg");
  EXPECT_EQ(legs[1].hip(), "RightHindUpLeg");
  EXPECT_EQ(legs[3].hip(), "RightFrontUpLeg");
  EXPECT_FALSE(legs[1].backward());
  EXPECT_TRUE(legs[3].backward());
  EXPECT_EQ(cat.walk().lands_size(), 4);
  const nanommo::rig::Rig& scorpion = content.monsters.rigs.at("scorpion");
  const std::vector<nanommo::rig::Leg> eight = nanommo::Legs(scorpion);
  ASSERT_EQ(eight.size(), 8u);
  EXPECT_EQ(eight[7].hip(), "RightLeg4");
  EXPECT_GT(eight[7].bend().y(), 0.0f);
  for (const std::string land : {"Meadows", "Ashlands"}) {
    EXPECT_TRUE(std::ranges::any_of(
        content.monsters.camps,
        [&](const nanommo::monsters::Camps& camp) {
          const auto body = content.monsters.bodies.find(
              content.monsters.kinds.at(camp.kind()).look().body());
          return camp.land() == land && body != content.monsters.bodies.end() &&
                 !body->second.rig().empty();
        }))
        << land;
  }
  EXPECT_GT(wildcat.fight().run_speed(), content.rig.run().speed());
}

TEST(Content, RefusesIdlesThatDontAddUp) {
  constexpr char kRig[] =
      "joints { name: \"Hips\" at { y: 1 } } "
      "joints { name: \"LeftHand\" parent: \"Hips\" "
      "at { x: 0.7 y: 1.4 } mirrored: true } "
      "joints { name: \"LeftUpLeg\" parent: \"Hips\" "
      "at { x: 0.1 y: 0.95 } mirrored: true } "
      "joints { name: \"LeftLeg\" parent: \"LeftUpLeg\" "
      "at { x: 0.1 y: 0.5 } mirrored: true } "
      "joints { name: \"LeftFoot\" parent: \"LeftLeg\" "
      "at { x: 0.1 y: 0.08 } mirrored: true } "
      "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" ankle: \"LeftFoot\" "
      "mirrored: true } "
      "walk { speed: 1.8 cycle_ms: 1000 stance: 0.6 } "
      "run { speed: 3.1 cycle_ms: 750 stance: 0.4 } "
      "idles { name: \"lean\" kind: STANCE weight: 1 "
      "move { keys { at_ms: 400 aside: 0.1 } } } ";
  const auto refused = [&](const std::string& idle) {
    return std::string(
        nanommo::ParseRig(absl::StrCat(kRig, idle)).status().message());
  };
  const auto nod = [](const std::string& fields, const std::string& move) {
    return absl::StrCat("idles { name: \"nod\" ", fields, " move { ", move,
                        " } } ");
  };
  const std::string nods =
      "keys { at_ms: 300 turns { joint: HIPS pitch: 9 } } keys { at_ms: 600 }";
  EXPECT_EQ(refused(nod("weight: 1", nods)), "");
  EXPECT_EQ(refused(nod("", nods)), "the idle \"nod\" has no weight");
  EXPECT_EQ(
      refused(absl::StrReplaceAll(nod("weight: 1", nods), {{"nod", "lean"}})),
      "an idle has the name \"lean\", which is empty or another's");
  EXPECT_EQ(refused(nod("weight: 1", "")),
            "the idle \"nod\" has nothing to play");
  EXPECT_EQ(refused(nod("weight: 1 kind: STANCE", "")), "");
  EXPECT_EQ(refused(nod("weight: 1",
                        "keys { at_ms: 300 turns { joint: HIPS pitch: 9 } }")),
            "the idle \"nod\" doesn't end as it began");
  EXPECT_EQ(
      refused(nod("weight: 1", "keys { at_ms: 600 } keys { at_ms: 300 }")),
      "the idle \"nod\" goes back in time");
  EXPECT_NE(refused(nod("weight: 1",
                        "keys { turns { bone: \"Tail\" pitch: 9 } } "
                        "keys { at_ms: 300 }")),
            "");
  EXPECT_EQ(refused(nod("weight: 1 over: \"lean\"", nods)), "");
  EXPECT_EQ(refused(nod("weight: 1 over: \"slouch\"", nods)),
            "the idle \"nod\" plays over \"slouch\", which takes a fidget and "
            "a stance");
  EXPECT_EQ(refused(nod("weight: 1 npcs: 1 first: true", nods)), "");
  EXPECT_EQ(refused(nod("weight: 1 first: true", nods)),
            "the idle \"nod\" comes first, which takes the NPCs that play it");
  EXPECT_EQ(refused(nod("weight: 1 npcs: 1 kind: STANCE first: true", nods)),
            "the idle \"nod\" comes first, which takes a fidget");

  const std::string shakes =
      "keys { at_ms: 100 aside: 0.1 } keys { at_ms: 200 aside: -0.1 "
      "repeat { last: 2 times: 3 every_ms: 200 } } keys { at_ms: 1000 }";
  const absl::StatusOr<nanommo::rig::Rig> shaken =
      nanommo::ParseRig(absl::StrCat(kRig, nod("weight: 1", shakes)));
  ASSERT_TRUE(shaken.ok()) << shaken.status();
  const nanommo::skills::Move& shake = shaken->idles(1).move();
  ASSERT_EQ(shake.keys_size(), 9);
  EXPECT_EQ(shake.keys(6).at_ms(), 700u);
  EXPECT_FLOAT_EQ(shake.keys(6).aside(), 0.1f);
  EXPECT_FLOAT_EQ(shake.keys(7).aside(), -0.1f);
  EXPECT_EQ(refused(nod("weight: 1",
                        absl::StrReplaceAll(shakes, {{"last: 2", "last: 3"}}))),
            "the idle \"nod\" repeats more than it has");

  const auto step = [&](const std::string& joint, const std::string& places) {
    return refused(nod("weight: 1", absl::StrCat("tracks { joint: \"", joint,
                                                 "\" ", places, " }")));
  };
  const std::string up = "places { at_ms: 200 at { y: 0.1 } } ";
  EXPECT_EQ(step("LeftFoot", up + "places { at_ms: 400 }"), "");
  EXPECT_EQ(step("LeftHand", "mirrored: true " + up + "places { at_ms: 400 }"),
            "");
  EXPECT_EQ(step("LeftFoot", up), "the idle \"nod\" doesn't end as it began");
  EXPECT_EQ(step("LeftFoot", up + "places { at_ms: 100 }"),
            "the idle \"nod\"'s LeftFoot goes back in time");
  EXPECT_EQ(step("LeftLeg", up + "places { at_ms: 400 }"),
            "the idle \"nod\" has a track of the joint \"LeftLeg\", which is "
            "no hand and no ankle of the rig");
  EXPECT_EQ(step("LeftFoot",
                 "places { at_ms: 200 at { y: -0.1 } } places { at_ms: 400 }"),
            "the idle \"nod\"'s LeftFoot goes under the ground");
  EXPECT_EQ(step("LeftHand",
                 "places { at_ms: 200 on: \"Hips\" } places { at_ms: 400 }"),
            "");
  EXPECT_EQ(step("LeftHand",
                 "places { at_ms: 200 on: \"Horn\" } places { at_ms: 400 }"),
            "the idle \"nod\"'s LeftHand goes to a joint Horn the rig doesn't "
            "have");
}

TEST(Content, RefusesAnIdleOfABodyThatItsRigCantPlay) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::rig::Idle& idle = *content.monsters.bodies.at("horse").add_idles();
  idle.set_name("wag");
  idle.set_weight(1);
  nanommo::skills::Turn& turn = *idle.mutable_move()->add_keys()->add_turns();
  turn.set_bone("Tail1");
  turn.set_yaw(9.0f);
  idle.mutable_move()->add_keys()->set_at_ms(300);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  turn.set_bone("LeftWing");
  EXPECT_NE(nanommo::CheckContent(content).message().find("LeftWing"),
            std::string::npos);
}

TEST(Content, RefusesMonsterRigsThatDontAddUp) {
  constexpr char kRig[] =
      "joints { name: \"Hips\" at { y: 0.4 } } "
      "joints { name: \"LeftUpLeg\" parent: \"Hips\" "
      "at { x: 0.07 y: 0.38 } mirrored: true } "
      "joints { name: \"LeftLeg\" parent: \"LeftUpLeg\" "
      "at { x: 0.07 y: 0.2 } mirrored: true } "
      "joints { name: \"LeftFoot\" parent: \"LeftLeg\" "
      "at { x: 0.07 y: 0.03 } mirrored: true } "
      "legs { hip: \"LeftUpLeg\" knee: \"LeftLeg\" ankle: \"LeftFoot\" "
      "mirrored: true } "
      "walk { speed: 0.5 cycle_ms: 800 stance: 0.6 } "
      "run { speed: 1.2 cycle_ms: 500 stance: 0.4 } ";
  auto refused = [](const std::string& text) {
    return std::string(nanommo::ParseMonsters(text).status().message());
  };
  const absl::StatusOr<nanommo::MonsterTable> table =
      nanommo::ParseMonsters(absl::StrCat(
          "kinds { id: 1 look { body: \"hen\" } fight { walk_speed: 0.8 } } "
          "bodies { name: \"hen\" rig: \"bird\" } "
          "rigs { name: \"bird\" ",
          kRig, "}"));
  ASSERT_TRUE(table.ok()) << table.status();
  EXPECT_TRUE(table->rigs.contains("bird"));

  EXPECT_EQ(refused(absl::StrCat("rigs { ", kRig, "}")),
            "a rig has the name \"\", which is empty or another's");
  EXPECT_EQ(refused(absl::StrCat("rigs { name: \"bird\" ", kRig,
                                 "} rigs { name: \"bird\" ", kRig, "}")),
            "a rig has the name \"bird\", which is empty or another's");
  EXPECT_EQ(refused("rigs { name: \"bird\" joints { name: \"Hips\" } }"),
            "in the rig \"bird\", the rig has no legs to walk on");
  EXPECT_EQ(refused("bodies { name: \"hen\" rig: \"bird\" }"),
            "the body \"hen\" is on a rig \"bird\" that isn't in the file");
  EXPECT_EQ(refused("kinds { id: 1 name: \"Hen\" fight { run_speed: -2 } }"),
            "the Hen walks at 0 m/s and runs at -2 m/s");
  EXPECT_EQ(
      refused("kinds { id: 1 name: \"Hen\" fight { reach: 1.5 girth: 2 } }"),
      "the Hen has a girth of 2 m, past its reach");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::figures::Part* part = content.monsters.bodies.at("cat").add_parts();
  part->set_shape(nanommo::figures::Part::SHAPE_BALL);
  part->set_bone("LeftArm");
  part->mutable_size()->set_x(0.1f);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the body cat has a part on a joint LeftArm that isn't in the rig");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.monsters.kinds.at(1).mutable_look()->set_swing(24);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Skeleton swings with the Pounce, which turns a bone Tail1 its "
            "rig doesn't have");

  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::skills::Look& pounce = *content.skills.by_id.at(24).mutable_look();
  nanommo::skills::Track& track = *pounce.mutable_variants(0)->add_tracks();
  track.set_joint("LeftHindFoot");
  track.add_places()->set_at_ms(100);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  track.set_joint("LeftWing");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Wildcat swings with the Pounce, where the move has a track of "
            "the joint \"LeftWing\", which is no hand and no ankle of the rig");
}

TEST(Content, ChecksTheMovesOfTheMonstersSkills) {
  const nanommo::Content game = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint32_t swing = game.monsters.kinds.at(4).look().swing();
  const auto refused = [&](const auto& change) {
    nanommo::Content content = game;
    nanommo::skills::Look& look =
        *content.skills.by_id.at(swing).mutable_look();
    change(look);
    return std::string(nanommo::CheckContent(content).message());
  };
  nanommo::skills::Cast slam;
  ASSERT_TRUE(google::protobuf::TextFormat::ParseFromString(
      R"pb(
        name: "Colossal Slam"
        move {
          keys { at_ms: 2000 }
          tracks {
            joint: "Blade"
            places { at_ms: 2000 target: true }
          }
        }
      )pb",
      &slam));

  EXPECT_EQ(refused([&](auto& look) { *look.mutable_casts(0) = slam; }), "");
  EXPECT_EQ(refused([&](auto& look) {
              slam.set_name("Colossal Slap");
              *look.mutable_casts(0) = slam;
              slam.set_name("Colossal Slam");
            }),
            "the Bone Cleave has a move for a Colossal Slap, which its "
            "monsters don't have");
  EXPECT_EQ(refused([&](auto& look) {
              *look.mutable_casts(0) = slam;
              nanommo::skills::Move& move =
                  *look.mutable_casts(0)->mutable_move();
              move.mutable_keys(0)->set_at_ms(1900);
              move.mutable_tracks(0)->mutable_places(0)->set_at_ms(1900);
            }),
            "the Bone Colossus's Colossal Slam lands at 2000 ms, where its "
            "move has no key");
  EXPECT_EQ(
      refused([&](auto& look) {
        *look.mutable_casts(0) = slam;
        look.mutable_casts(0)->mutable_move()->mutable_tracks(0)->set_joint(
            "LeftFoot");
      }),
      "the Skeleton swings with the Bone Cleave, where the move's LeftFoot "
      "goes to the target, which takes a blade");
}

TEST(Content, RefusesItemsThatDontAddUp) {
  constexpr char kSword[] =
      "items { id: 1 name: \"Sword\" weapon {} "
      "equip { slot: SLOT_MAIN_HAND } } ";
  EXPECT_TRUE(nanommo::ParseItems(kSword).ok());
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 weapon { reech: 2 } }")
                .status()
                .message(),
            "line 1: Message type \"nanommo.items.Weapon\" has no field named "
            "\"reech\".");
  EXPECT_FALSE(nanommo::ParseItems(absl::StrCat(kSword, kSword)).ok());
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Sword\" weapon {} "
                                "equip { slot: SLOT_HEAD } }")
                .status()
                .message(),
            "the Sword is a weapon, so it's held in the main hand");
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Cap\" equip {} }")
                .status()
                .message(),
            "the Cap is worn, but has no slot to be worn in");

  EXPECT_TRUE(nanommo::ParseItems("items { id: 1 name: \"Cap\" look { parts { "
                                  "shape: SHAPE_BALL bone: \"Head\" "
                                  "size { x: 0.2 y: 0.1 z: 0.2 } } } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Cap\" look { parts { "
                                "shape: SHAPE_BALL bone: \"Head\" } } }")
                .status()
                .message(),
            "the Cap's look: a ball on the Head needs a size each way");
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Coat\" look { hood { "
                                "shape: SHAPE_BALL bone: \"Neck\" } } }")
                .status()
                .message(),
            "the Coat's look: a ball on the Neck needs a size each way");

  EXPECT_TRUE(
      nanommo::ParseItems("items { id: 1 name: \"Bone\" stack: 50 }").ok());
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Bone\" stack: 50 "
                                "rolls { stat: STAT_DAMAGE max: 2 } }")
                .status()
                .message(),
            "the Bone stacks, so it can't be worn, or have rolls");
  EXPECT_TRUE(nanommo::ParseItems("items { id: 1 name: \"Blade\" "
                                  "rolls { stat: STAT_DAMAGE max: 2 } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseItems("items { id: 1 name: \"Blade\" "
                                "rolls { stat: STAT_DAMAGE min: 3 max: 2 } }")
                .status()
                .message(),
            "the Blade rolls from 3 to 2 on STAT_DAMAGE");

  EXPECT_TRUE(
      nanommo::ParseItems(absl::StrCat(kSword, "starting { item: 1 }")).ok());
  EXPECT_EQ(nanommo::ParseItems(absl::StrCat(kSword, "starting { item: 2 }"))
                .status()
                .message(),
            "there's no item 2 to start with");
  EXPECT_EQ(
      nanommo::ParseItems(absl::StrCat(kSword, "starting { item: 1 count: 2 }"))
          .status()
          .message(),
      "a new player starts with 2 of the Sword, which don't fit in a "
      "slot");
  EXPECT_TRUE(nanommo::ParseItems(absl::StrCat(kSword, "retired: 2")).ok());
  EXPECT_EQ(nanommo::ParseItems(absl::StrCat(kSword, "retired: 1"))
                .status()
                .message(),
            "the Sword has the id 1, which is retired");
}

std::string LookProblem(std::string_view look) {
  const absl::StatusOr<nanommo::ItemTable> items = nanommo::ParseItems(
      absl::StrCat("items { id: 1 name: \"Pike\" look { ", look, " } }"));
  return items.ok() ? "" : std::string(items.status().message());
}

TEST(Content, RefusesTwoHandedItemsWithoutAPlaceForEachHand) {
  const auto problem = [](std::string_view slot, std::string_view look) {
    return nanommo::ParseItems(
               absl::StrCat("items { id: 1 name: \"Pike\" equip { slot: ", slot,
                            " two_handed: true } look { ", look, " } }"))
        .status();
  };
  constexpr char kHeld[] = "polearm {} length: 2 grip: 0.3 second_grip: 0.5";
  EXPECT_TRUE(problem("SLOT_MAIN_HAND", kHeld).ok());
  EXPECT_EQ(problem("SLOT_OFF_HAND", kHeld).message(),
            "the Pike is two-handed, which needs the main hand and a "
            "second_grip");
  EXPECT_EQ(
      problem("SLOT_MAIN_HAND", "polearm {} length: 2 grip: 0.3").message(),
      "the Pike is two-handed, which needs the main hand and a second_grip");
}

TEST(Content, KeepsATwoHandedWeaponOutOfTheOffHand) {
  const nanommo::ItemTable items = nanommo::ReadContent(NANOMMO_CONTENT)->items;
  constexpr uint32_t kSword = 1;
  constexpr uint32_t kGreatsword = 23;
  const auto fits = [&](uint32_t id, nanommo::items::Slot slot) {
    return nanommo::GoesIn(items.by_id.at(id), slot);
  };
  EXPECT_TRUE(fits(kSword, nanommo::items::SLOT_OFF_HAND));
  EXPECT_TRUE(fits(kGreatsword, nanommo::items::SLOT_MAIN_HAND));
  EXPECT_FALSE(fits(kGreatsword, nanommo::items::SLOT_OFF_HAND));
}

TEST(Content, RefusesWeaponsThatWouldntForge) {
  EXPECT_EQ(LookProblem("polearm {} length: 2 grip: 0.3 second_grip: 1.2"),
            "the Pike's look: the left hand holds it 1.2 of the way up, where "
            "it holds it from 0 to 1");
  EXPECT_EQ(LookProblem("polearm {} length: 2 grip: 0.3 second_grip: 0.32"),
            "the Pike's look: the hands hold it 0.3 and 0.32 of the way up its "
            "2 m, where they need 0.1 m between them");
  EXPECT_EQ(LookProblem("polearm {} length: 2.2 grip: 0.3"), "");
  EXPECT_EQ(LookProblem("polearm {} grip: 0.3"),
            "the Pike's look: a weapon 0 m long, held 0.3 of the way up, "
            "where it's longer than 0 and held from 0 to 1 of the way");
  EXPECT_EQ(LookProblem("sword {} length: 1 grip: 1.5"),
            "the Pike's look: a weapon 1 m long, held 1.5 of the way up, "
            "where it's longer than 0 and held from 0 to 1 of the way");

  EXPECT_EQ(LookProblem("staff {} length: 1.8 raise: -90"), "");
  EXPECT_EQ(LookProblem("staff {} length: 1.8 raise: 400"),
            "the Pike's look: a weapon is raised 400 degrees, where it's "
            "raised from -180 to 180");

  EXPECT_EQ(LookProblem("sword { curve: 0.1 wraps: 64 } length: 1"), "");
  EXPECT_EQ(LookProblem("sword { blade: 1.2 } length: 1"),
            "the Pike's look: a sword's blade takes 1.2 of its length, where "
            "it takes more than 0 and less than 1");
  EXPECT_EQ(LookProblem("sword { curve: 0.8 } length: 1"),
            "the Pike's look: a sword's curve is 0.8, where it bows from -0.5 "
            "to 0.5 of its length");
  EXPECT_EQ(LookProblem("sword { wraps: 5000 } length: 1"),
            "the Pike's look: a sword has 5000 turns of wrapping, past the "
            "most, 64");

  EXPECT_EQ(LookProblem("sword { crystal {} } length: 1"), "");
  EXPECT_EQ(LookProblem("sword { crystal { depth: 0.6 uneven: 1 shards: 24 "
                        "roots: 12 } } length: 1"),
            "");
  EXPECT_EQ(LookProblem("sword { crystal { depth: 0 } } length: 1"),
            "the Pike's look: a crystal's depth is 0, where it needs more than "
            "0");
  EXPECT_EQ(LookProblem("sword { crystal { uneven: 1.5 } } length: 1"),
            "the Pike's look: a crystal is uneven by 1.5, where it is uneven "
            "by 0 to 1");
  EXPECT_EQ(LookProblem("sword { crystal { shards: 25 } } length: 1"),
            "the Pike's look: a crystal has 25 shards, past the most, 24");
  EXPECT_EQ(LookProblem("sword { crystal { roots: 13 } } length: 1"),
            "the Pike's look: a crystal has 13 roots, past the most, 12");

  EXPECT_EQ(LookProblem("polearm { head: HEAD_HALBERD head_length: 0.9 "
                        "butt: 0.3 tassel: 0.2 bands: 32 } length: 1.5"),
            "");
  EXPECT_EQ(LookProblem("polearm { head_length: 1.3 } length: 1.5"),
            "the Pike's look: a polearm's head takes 1.47 m of its 1.5 m, "
            "which leaves less than 0.1 m of shaft");
  EXPECT_EQ(LookProblem("polearm { shaft: -0.03 } length: 2"),
            "the Pike's look: a polearm's shaft is -0.03, where it needs more "
            "than 0");
  EXPECT_EQ(LookProblem("polearm { tassel: -1 } length: 2"),
            "the Pike's look: a polearm's tassel is -1, below 0");
  EXPECT_EQ(LookProblem("polearm { bands: 33 } length: 2"),
            "the Pike's look: a polearm has 33 bands, past the most, 32");

  EXPECT_EQ(LookProblem("axe { blades: 2 curve: -0.05 } length: 1"), "");
  EXPECT_EQ(LookProblem("axe { blades: 3 } length: 1"),
            "the Pike's look: an axe has 3 blades, where it has 1 or 2");
  EXPECT_EQ(LookProblem("axe { reach: 0.02 } length: 1"),
            "the Pike's look: an axe's reach is 0.02, where its edge stands "
            "out past the haft, of 0.036");
  EXPECT_EQ(LookProblem("axe { bit: 1 } length: 1"),
            "the Pike's look: an axe's head takes 1.05 m of its 1 m, which "
            "leaves less than 0.1 m of shaft");

  EXPECT_EQ(LookProblem("mace { head: HEAD_SPIKED points: 48 } length: 1"), "");
  EXPECT_EQ(LookProblem("mace { head: HEAD_SPIKED points: 4000 } length: 1"),
            "the Pike's look: a mace has 4000 flanges or spikes, past the "
            "most, 48");
  EXPECT_EQ(LookProblem("mace { size: 0 } length: 1"),
            "the Pike's look: a mace's size is 0, where it needs more than 0");

  EXPECT_EQ(LookProblem("staff { strands: 6 twist: 3 glow: 0 } length: 1.8"),
            "");
  EXPECT_EQ(LookProblem("staff { strands: 0 } length: 1.8"),
            "the Pike's look: a staff has 0 strands, where it has 1 to 6");
  EXPECT_EQ(LookProblem("staff { twist: -1 } length: 1.8"),
            "the Pike's look: a staff's strands turn -1 times, where they turn "
            "from 0 to 24");
  EXPECT_EQ(LookProblem("staff { glow: 50 } length: 1.8"),
            "the Pike's look: a staff's glow is 50, where it glows from 0 to "
            "10");
  EXPECT_EQ(LookProblem("staff { gem: GEM_CRYSTAL size: 1 } length: 1.8"),
            "the Pike's look: a staff's head takes 2.435 m of its 1.8 m, which "
            "leaves less than 0.1 m of shaft");

  EXPECT_EQ(LookProblem("mace { glow: 10 } length: 1"), "");
  EXPECT_EQ(LookProblem("axe { glow: -1 } length: 1"),
            "the Pike's look: an axe's glow is -1, where it glows from 0 to "
            "10");
  EXPECT_EQ(LookProblem("sword { glow: 11 } length: 1"),
            "the Pike's look: a sword's glow is 11, where it glows from 0 to "
            "10");
}

TEST(Content, RefusesMonstersAndNpcsInLandsTheWorldHasnt) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.monsters.camps.front().set_land("Marsh");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "there's no land called Marsh");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.spawns.front().set_land("Marsh");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "there's no land called Marsh");
}

TEST(Content, RefusesMonstersThatDontAddUp) {
  EXPECT_TRUE(
      nanommo::ParseMonsters("kinds { id: 1 } "
                             "spawns { kind: 1 land: \"Meadows\" x: 5 }")
          .ok());
  EXPECT_FALSE(nanommo::ParseMonsters("kinds { id: 1 } "
                                      "spawns { kind: 2 land: \"Meadows\" }")
                   .ok());

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::monsters::Spawn home;
  home.set_kind(1);
  home.set_land("Meadows");
  home.set_x(5.0f);
  content.monsters.kinds.at(1).mutable_fight()->set_leash(6.0f);
  content.monsters.spawns.push_back(home);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Skeleton at 5, 0 could chase players in the middle of the "
            "Meadows");
}

TEST(Content, RefusesBodiesThatDontAddUp) {
  EXPECT_TRUE(nanommo::ParseMonsters("kinds { id: 1 look { body: \"bones\" } } "
                                     "bodies { name: \"bones\" }")
                  .ok());
  EXPECT_EQ(nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                                   "look { body: \"bones\" } }")
                .status()
                .message(),
            "the Skeleton has a body \"bones\" that isn't in the file");
  EXPECT_EQ(nanommo::ParseMonsters("bodies { name: \"bones\" } "
                                   "bodies { name: \"bones\" }")
                .status()
                .message(),
            "a body has the name \"bones\", which is empty or another's");
  EXPECT_FALSE(nanommo::ParseMonsters("bodies {}").ok());

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  nanommo::figures::Part* part =
      content.monsters.bodies.at("skeleton").add_parts();
  part->set_shape(nanommo::figures::Part::SHAPE_BALL);
  part->set_bone("Tail");
  EXPECT_FALSE(nanommo::CheckContent(content).ok());
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.monsters.kinds.at(1).mutable_look()->set_holds(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Skeleton holds an item 99 that isn't in the items file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.monsters.kinds.at(1).mutable_look()->set_swing(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Skeleton swings with a skill 99 that isn't in the skills "
            "file");
}

TEST(Content, RefusesLootThatDoesntAddUp) {
  EXPECT_TRUE(
      nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                             "loot { item: 3 chance: 0.5 min: 1 max: 3 } }")
          .ok());
  EXPECT_EQ(nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                                   "loot { item: 3 } }")
                .status()
                .message(),
            "the Skeleton drops item 3 with a chance of 0, which has to be "
            "more than 0 and at most 1");
  EXPECT_FALSE(nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                                      "loot { item: 3 chance: 1.5 } }")
                   .ok());
  EXPECT_EQ(
      nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                             "loot { item: 3 chance: 0.5 min: 3 max: 1 } }")
          .status()
          .message(),
      "the Skeleton drops from 3 to 1 of item 3");
  EXPECT_EQ(nanommo::ParseMonsters("kinds { id: 1 name: \"Skeleton\" "
                                   "gold { min: 9 max: 2 } }")
                .status()
                .message(),
            "the Skeleton drops from 9 to 2 gold");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(std::ranges::any_of(content.monsters.kinds, [](const auto& kind) {
    return !kind.second.loot().empty();
  }));
  nanommo::monsters::Drop* drop = content.monsters.kinds.at(1).add_loot();
  drop->set_item(99);
  drop->set_chance(0.5f);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Skeleton drops an item 99 that isn't in the items file");
}

TEST(Content, RefusesPeacefulMonstersWithSomethingToFightFor) {
  const auto message = [](const std::string& more) {
    return std::string(
        nanommo::ParseMonsters(
            absl::StrCat("kinds { id: 1 name: \"Grazer\" peaceful: true ", more,
                         " }"))
            .status()
            .message());
  };
  const std::string refused =
      "the Grazer is peaceful, and has skills, phases or a reward";

  EXPECT_EQ(message("max_health: 100"), "");
  EXPECT_EQ(message("experience: 5"), refused);
  EXPECT_EQ(message("gold { min: 1 max: 2 }"), refused);
  EXPECT_EQ(message("loot { item: 3 chance: 0.5 }"), refused);
  EXPECT_EQ(message("phases { health: 100 }"), refused);
  EXPECT_EQ(message("fight { turn: -5 }"),
            "the Grazer turns at -5 degrees a second");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint32_t hunted = content.quests.at(1).kill().monster();
  const uint64_t hash = nanommo::ClientHash(content);
  content.monsters.kinds.at(hunted).set_peaceful(true);
  EXPECT_NE(nanommo::ClientHash(content), hash);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            absl::StrCat("the Webs by the Road asks to kill a ",
                         content.monsters.kinds.at(hunted).name(),
                         ", which is peaceful"));
}

TEST(Content, ReadsTheMonstersSkills) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(content.monsters.kinds.at(1).skills().empty());

  const nanommo::monsters::Skill& slam = content.monsters.kinds.at(2).skills(0);
  EXPECT_EQ(slam.name(), "Ground Slam");
  EXPECT_EQ(slam.shape(), nanommo::monsters::CIRCLE);
  EXPECT_GT(slam.damage(), content.monsters.kinds.at(2).fight().damage());
  const nanommo::monsters::Skill& sweep =
      content.monsters.kinds.at(3).skills(0);
  EXPECT_EQ(sweep.name(), "Bone Sweep");
  EXPECT_EQ(sweep.shape(), nanommo::monsters::CONE);
  EXPECT_GT(sweep.arc(), 0.0f);
}

TEST(Content, RefusesMonsterSkillsThatDontAddUp) {
  const auto slam = [](std::string_view skill) {
    return nanommo::ParseMonsters(
               absl::StrCat("kinds { id: 1 name: \"Ash Skeleton\" skills { ",
                            "id: 1 name: \"Slam\" ", skill, " } }"))
        .status();
  };
  EXPECT_TRUE(
      slam("size: 3 range: 1.5 telegraph_ms: 500 cooldown_ms: 500").ok());
  EXPECT_EQ(slam("range: 1.5 telegraph_ms: 500 cooldown_ms: 500").message(),
            "the Ash Skeleton's Slam has no size");
  EXPECT_EQ(
      slam("shape: CONE size: 3 range: 1.5 telegraph_ms: 500 cooldown_ms: 500")
          .message(),
      "the Ash Skeleton's Slam is a cone without an arc");
  EXPECT_TRUE(slam("shape: CONE size: 3 arc: 90 range: 1.5 telegraph_ms: 500 "
                   "cooldown_ms: 500")
                  .ok());
  EXPECT_EQ(slam("size: 3 telegraph_ms: 500 cooldown_ms: 500").message(),
            "the Ash Skeleton's Slam has no range");
  EXPECT_EQ(
      slam("size: 3 range: 4 telegraph_ms: 500 cooldown_ms: 500").message(),
      "the Ash Skeleton's Slam starts from 4 metres, outside its 3");
  EXPECT_EQ(
      slam("size: 3 range: 1.5 telegraph_ms: 499 cooldown_ms: 500").message(),
      "the Ash Skeleton's Slam shows for 499 ms, too short to step out "
      "of: it needs 500 at least");
  EXPECT_EQ(
      slam("size: 3 range: 1.5 telegraph_ms: 2000 cooldown_ms: 1999").message(),
      "the Ash Skeleton's Slam cools down in 1999 ms, before it lands, "
      "at 2000");

  EXPECT_EQ(nanommo::ParseMonsters(
                "kinds { id: 1 skills { name: \"Slam\" size: 3 range: 1.5 "
                "telegraph_ms: 500 cooldown_ms: 500 } }")
                .status()
                .message(),
            "the Slam has no id");
}

TEST(Content, ReadsTheBoss) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::monsters::Kind& colossus = content.monsters.kinds.at(4);
  EXPECT_EQ(colossus.name(), "Bone Colossus");
  ASSERT_EQ(colossus.phases_size(), 3);
  EXPECT_EQ(colossus.phases(0).health(), 100u);
  for (int i = 1; i < colossus.phases_size(); ++i) {
    EXPECT_LT(colossus.phases(i).health(), colossus.phases(i - 1).health());
    EXPECT_GT(colossus.phases(i).skills_size(),
              colossus.phases(i - 1).skills_size());
  }
  const auto home = std::ranges::find(content.monsters.spawns, 4u,
                                      &nanommo::monsters::Spawn::kind);
  ASSERT_NE(home, content.monsters.spawns.end());
  EXPECT_EQ(home->land(), "Ashlands");
  EXPECT_GT(std::hypot(home->x(), home->z()), 40.0f);
  EXPECT_EQ(std::ranges::count(content.monsters.spawns, 4u,
                               &nanommo::monsters::Spawn::kind),
            1);
}

TEST(Content, StandsTheBossesOnOpenGround) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int bosses = 0;
  for (const nanommo::monsters::Spawn& home : content.monsters.spawns) {
    if (content.monsters.kinds.at(home.kind()).phases().empty()) {
      continue;
    }
    ++bosses;
    const int land = nanommo::LandNamed(home.land());
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(content.world, land));
    for (float x = -5.0f; x <= 5.0f; x += 1.0f) {
      for (float z = -5.0f; z <= 5.0f; z += 1.0f) {
        if (std::hypot(x, z) <= 5.0f) {
          EXPECT_TRUE(terrain.Walkable(home.x() + x, home.z() + z))
              << home.land() << ", " << x << ", " << z;
        }
      }
    }
  }
  EXPECT_EQ(bosses, 4);
}

TEST(Content, KeepsSkeletonsOutOfTheMeadows) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto skeletons = [&](const auto& places, std::string_view land) {
    return std::ranges::count_if(places, [&](const auto& place) {
      const nanommo::monsters::Kind& kind =
          content.monsters.kinds.at(place.kind());
      return place.land() == land && kind.look().body() == "skeleton";
    });
  };
  EXPECT_EQ(skeletons(content.monsters.camps, "Meadows"), 0);
  EXPECT_EQ(skeletons(content.monsters.spawns, "Meadows"), 0);
  EXPECT_GE(skeletons(content.monsters.camps, "Ashlands"), 2);
}

TEST(Content, ReadsTheBroodMother) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::monsters::Kind& mother = content.monsters.kinds.at(9);
  EXPECT_EQ(mother.name(), "Brood Mother");
  EXPECT_TRUE(mother.look().spider());
  EXPECT_GT(mother.look().height(), 3.0f);
  EXPECT_LT(mother.fight().hit_ms(), mother.fight().swing_ms());
  ASSERT_EQ(mother.phases_size(), 3);
  EXPECT_EQ(mother.phases(1).adds(0).kind(), 8u);
  const auto home = std::ranges::find(content.monsters.spawns, 9u,
                                      &nanommo::monsters::Spawn::kind);
  ASSERT_NE(home, content.monsters.spawns.end());
  EXPECT_EQ(home->land(), "Meadows");
  EXPECT_GT(std::hypot(home->x(), home->z()), 60.0f);
  EXPECT_EQ(std::ranges::count(content.monsters.spawns, 9u,
                               &nanommo::monsters::Spawn::kind),
            1);
}

TEST(Content, RefusesPhasesThatDontAddUp) {
  const auto boss = [](std::string_view phases) {
    return nanommo::ParseMonsters(
               absl::StrCat("kinds { id: 1 name: \"Colossus\" skills { id: 1 ",
                            "name: \"Slam\" size: 3 range: 1.5 telegraph_ms: ",
                            "500 cooldown_ms: 500 } ", phases, " }"))
        .status();
  };
  EXPECT_TRUE(boss("phases { health: 100 skills: 1 } "
                   "phases { health: 60 skills: 1 }")
                  .ok());
  EXPECT_EQ(boss("phases { health: 90 }").message(),
            "the Colossus's phase 1 starts at 90% of its health, not at 100%");
  EXPECT_EQ(boss("phases { health: 100 } phases { health: 0 }").message(),
            "the Colossus's phase 2 starts at 0%, when it's dead");
  EXPECT_EQ(boss("phases { health: 100 } phases { health: 60 } "
                 "phases { health: 60 }")
                .message(),
            "the Colossus's phase 3 starts at 60%, which isn't below phase "
            "2's 60%");
  EXPECT_EQ(boss("phases { health: 100 skills: 2 }").message(),
            "the Colossus's phase 1 uses a skill 2 it doesn't have");

  const auto calls = [](std::string_view adds) {
    return nanommo::ParseMonsters(
               absl::StrCat("kinds { id: 1 name: \"Colossus\" phases { ",
                            "health: 100 ", adds, " } } ",
                            "kinds { id: 2 name: \"Skeleton\" }"))
        .status();
  };
  EXPECT_TRUE(calls("adds { kind: 2 count: 2 }").ok());
  EXPECT_EQ(calls("adds { kind: 3 count: 2 }").message(),
            "the Colossus's phase 1 calls up a kind 3 that isn't in the file");
  EXPECT_EQ(calls("adds { kind: 2 }").message(),
            "the Colossus's phase 1 calls up no Skeletons");
}

TEST(Content, RefusesNpcsThatDontAddUp) {
  EXPECT_TRUE(nanommo::ParseNpcs("kinds { id: 1 look { skin: 0xF1C49CFF } } "
                                 "spawns { kind: 1 land: \"Meadows\" }")
                  .ok());
  EXPECT_FALSE(nanommo::ParseNpcs("kinds { id: 1 look { skin: 0xF1C49CFF } } "
                                  "spawns { kind: 2 land: \"Meadows\" }")
                   .ok());
  EXPECT_EQ(
      nanommo::ParseNpcs("kinds { id: 1 name: \"Guard\" }").status().message(),
      "the Guard has no skin");
  EXPECT_EQ(
      nanommo::ParseNpcs("kinds { id: 1 name: \"Tom\" look { body: \"cat\" } }")
          .status()
          .message(),
      "the Tom has a body without a height");
  EXPECT_TRUE(nanommo::ParseNpcs("kinds { id: 1 name: \"Tom\" look { "
                                 "body: \"cat\" height: 0.5 girth: 2 } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseNpcs("kinds { id: 1 name: \"Tom\" look { "
                               "body: \"cat\" height: 0.5 girth: 3 } }")
                .status()
                .message(),
            "the Tom has a girth of 3, which is for a body, from 1 to 2.5");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.npcs.kinds.at(1).mutable_look()->add_wearing(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard wears an item 99 that isn't in the items file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.kinds.at(1).mutable_look()->set_hair(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard has a hair 99 that isn't in the figures file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.kinds.at(1).mutable_look()->set_build(9);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard has a build 9 that isn't in the rig file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.kinds.at(1).mutable_look()->set_mouth(9);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard has eyes, eye lines or a mouth that aren't in the "
            "figures file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.kinds.at(1).mutable_look()->set_body("dog");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard has a body \"dog\" that isn't in the monsters file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.npcs.kinds.at(1).add_teaches(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard teaches a skill 99 that isn't in the skills file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::npcs::Ware* ware = content.npcs.kinds.at(1).add_sells();
  ware->set_item(31);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard sells the Kitten for nothing, where it needs a price");
  ware->set_price(5);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  ware->set_item(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard sells an item 99 that isn't in the items file");
}

TEST(Content, SellsEachItem) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  std::set<uint32_t> sold;
  for (const auto& [id, kind] : content.npcs.kinds) {
    for (const nanommo::npcs::Ware& ware : kind.sells()) {
      sold.insert(ware.item());
    }
  }
  for (const auto& [id, item] : content.items.by_id) {
    EXPECT_TRUE(sold.contains(id)) << "no NPC sells the " << item.name();
  }
}

TEST(Content, RefusesARouteThatAnNpcCantWalk) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::npcs::Spawn& spawn = content.npcs.spawns.emplace_back();
  spawn.set_kind(1);
  spawn.set_land("Meadows");
  spawn.set_z(2.0f);
  spawn.mutable_route();
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard in Meadows has a route without stops");
  nanommo::npcs::Stop* stop = spawn.mutable_route()->add_stops();
  stop->set_x(2.0f);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  stop->set_x(0.0f);
  stop->set_z(-9.0f);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard in Meadows has a stop at 0, -9, in a building");
  stop->set_x(70.0f);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Guard in Meadows has a stop at 70, -9, further than 60 m from "
            "its place");
}

TEST(Content, RefusesIdlesForNpcsThatDontAddUp) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::rig::Idle* nod = content.rig.add_idles();
  nod->set_name("nod");
  nod->add_npcs(2);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  nod->add_npcs(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the idle \"nod\" is for an NPC 99 that isn't in the NPCs file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::rig::Idle* washes =
      content.monsters.bodies.at("skeleton").mutable_idles(0);
  washes->add_npcs(2);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            absl::StrCat("in the body \"skeleton\", the idle \"",
                         washes->name(), "\" is for NPCs"));
}

TEST(Content, RefusesPetsThatDontAddUp) {
  const nanommo::Content whole = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto with = [&whole](auto change) {
    nanommo::Content content = whole;
    change(content.items.by_id.at(31));
    return nanommo::CheckContent(content);
  };
  EXPECT_TRUE(with([](nanommo::items::Item&) {}).ok());
  EXPECT_EQ(with([](nanommo::items::Item& item) {
              item.mutable_look()->mutable_pet()->set_body("owl");
            }).message(),
            "the Kitten has a body owl that isn't in the monsters file");
  EXPECT_EQ(with([](nanommo::items::Item& item) {
              item.mutable_look()->mutable_pet()->clear_height();
            }).message(),
            "the Kitten is a pet with no height");
  EXPECT_EQ(with([](nanommo::items::Item& item) {
              item.mutable_look()->clear_pet();
            }).message(),
            "the Kitten goes in the pet slot, but its look has no pet");
  EXPECT_EQ(with([](nanommo::items::Item& item) {
              item.mutable_equip()->set_slot(nanommo::items::SLOT_HEAD);
            }).message(),
            "the Kitten has a pet in its look, but doesn't go in the pet slot");
}

TEST(Content, RefusesACorruptionThatDoesntAddUp) {
  const auto creatures = [](std::string_view fields) {
    return std::string(
        nanommo::ParseCorruption(absl::StrCat("creatures { ", fields, " }"))
            .status()
            .message());
  };
  EXPECT_EQ(creatures("chance: 0.05 health: 2.5 damage: 1.6 reward: 2"), "");
  EXPECT_EQ(creatures("chance: 1.5 health: 2 damage: 2 reward: 2"),
            "a creature is corrupted with a chance of 1.5, which isn't from 0 "
            "to 1");
  EXPECT_EQ(creatures("chance: 0.05 health: 2.5 damage: 0.5 reward: 2"),
            "the damage of a corrupted creature is times 0.5, which is less "
            "than 1");

  const auto ground = [](std::string_view fields) {
    return std::string(
        nanommo::ParseCorruption(
            absl::StrCat("grounds { most: 1 rests_s { least: 1 most: 1 } "
                         "stays_s { least: 1 most: 1 } ",
                         fields, " }"))
            .status()
            .message());
  };
  EXPECT_EQ(ground("lands: 'Crypt' radius { least: 3 most: 4 } rises_s: 9 "
                   "hurts: 0.1 hurts_ms: 1000"),
            "");
  EXPECT_EQ(ground("radius { least: 3 most: 4 } rises_s: 9"),
            "a ground is for no land");
  EXPECT_EQ(ground("lands: 'Crypt' radius { least: 5 most: 4 } rises_s: 9"),
            "the radius of the ground goes from 5 to 4");
  EXPECT_EQ(ground("lands: 'Crypt' radius { least: 5 most: 9 } rises_s: 9"),
            "a patch of ground is 9 meters in radius, over 7");
  EXPECT_EQ(ground("lands: 'Crypt' radius { least: 3 most: 4 }"),
            "the ground comes up in no time, where rises_s needs seconds");
  EXPECT_EQ(ground("lands: 'Crypt' radius { least: 3 most: 4 } rises_s: 9 "
                   "hurts: 0.5 hurts_ms: 1000"),
            "the ground takes 0.5 of the health at a time, which isn't from 0 "
            "to 0.2");
  EXPECT_EQ(ground("lands: 'Crypt' lands: 'Crypt' rises_s: 9 "
                   "radius { least: 3 most: 4 }"),
            "two grounds are for Crypt");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.corruption.mutable_grounds(0)->add_lands("Atlantis");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "there's no land called Atlantis");
}

TEST(Content, RefusesFactionsThatDontAddUp) {
  const auto factions = [](std::string_view fields) {
    return nanommo::ParseFactions(
        absl::StrCat("factions { id: 1 name: \"Concordia\" ", fields, " }"));
  };
  EXPECT_TRUE(factions("color: 0x4A90E2FF herald: 7").ok());
  EXPECT_EQ(factions("herald: 7").status().message(),
            "Concordia has no colour");
  EXPECT_EQ(factions("color: 0x4A90E2FF").status().message(),
            "Concordia has no herald");
  EXPECT_EQ(
      nanommo::ParseFactions(
          "factions { id: 1 name: \"Concordia\" color: 0x4A90E2FF herald: 7 } "
          "factions { id: 2 name: \"Fortuna\" color: 0xE8C547FF herald: 7 }")
          .status()
          .message(),
      "two factions have the herald 7");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.factions.at(1).set_herald(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Concordia has a herald 99 that isn't in the NPCs file");
}

TEST(Content, RefusesUniformsThatDontAddUp) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const auto refusal = [&content](uint32_t item) {
    nanommo::Content changed = content;
    changed.factions.at(1).add_uniform(item);
    return std::string(nanommo::CheckContent(changed).message());
  };
  EXPECT_EQ(refusal(999),
            "the uniform of Concordia has an item 999 that isn't in the items "
            "file");
  EXPECT_EQ(refusal(1),
            "the uniform of Concordia has the Sword, which isn't clothing");
  EXPECT_EQ(refusal(8),
            "the uniform of Concordia has the Plain Jacket over another of its "
            "items");
}

TEST(Content, DressesTheFactionsInUniformsWithACloakAndNoStats) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (const auto& [id, faction] : content.factions) {
    std::set<nanommo::items::Slot> slots;
    for (const uint32_t item : faction.uniform()) {
      const nanommo::items::Item& piece = content.items.by_id.at(item);
      slots.insert(piece.equip().slot());
      EXPECT_TRUE(piece.equip().modifiers().empty()) << piece.name();
      if (piece.equip().slot() == nanommo::items::SLOT_BACK) {
        EXPECT_EQ(piece.look().cloak().emblem(), faction.emblem());
      }
    }
    EXPECT_EQ(slots.size(), 4u) << faction.name();
    EXPECT_FALSE(slots.contains(nanommo::items::SLOT_HEAD)) << faction.name();
    EXPECT_TRUE(slots.contains(nanommo::items::SLOT_BACK)) << faction.name();
  }
}

TEST(Content, CutsAnItemLikeAnotherInOtherColors) {
  constexpr std::string_view kCoat = R"pb(
    items {
      id: 1
      name: "Coat"
      equip { slot: SLOT_BODY }
      look {
        tucks_hair: true
        parts {
          shape: SHAPE_BALL
          bone: "Head"
          size { x: 0.1 y: 0.1 z: 0.1 }
          color: 0x112233FF
        }
      }
    }
  )pb";
  const auto cut = [&](std::string_view look) {
    return nanommo::ParseItems(absl::StrCat(
        kCoat,
        "items { id: 2 name: \"Livery\" equip { slot: SLOT_BODY } look { ",
        look, " } }"));
  };
  const absl::StatusOr<nanommo::ItemTable> items =
      cut("cut: 1 dyes { from: 0x112233FF to: 0xAA0000FF }");
  ASSERT_TRUE(items.ok()) << items.status();
  const nanommo::items::Look& livery = items->by_id.at(2).look();
  ASSERT_EQ(livery.parts_size(), 1);
  EXPECT_EQ(livery.parts(0).color(), 0xAA0000FF);
  EXPECT_TRUE(livery.tucks_hair());
  EXPECT_EQ(items->by_id.at(1).look().parts(0).color(), 0x112233FF);

  EXPECT_EQ(
      cut("cut: 1 dyes { from: 0x445566FF to: 0xAA0000FF }").status().message(),
      "the Livery dyes the color 0x445566ff, which the Coat doesn't have");
  EXPECT_EQ(cut("cut: 2").status().message(),
            "the Livery is cut like item 2, which can't be copied");
}

TEST(Content, FillsInWhatTheClothesAreMadeOf) {
  const absl::StatusOr<nanommo::ItemTable> items = nanommo::ParseItems(R"pb(
    items {
      id: 1
      name: "Livery"
      equip { slot: SLOT_BODY }
      look { cut: 2 }
    }
    items {
      id: 2
      name: "Coat"
      equip { slot: SLOT_BODY }
      look {
        surface: LEATHER
        parts {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.1 y: 0.1 z: 0.1 }
        }
        parts {
          shape: SHAPE_BALL
          bone: "Head"
          size { x: 0.1 y: 0.1 z: 0.1 }
          surface: STEEL
        }
      }
    }
    items {
      id: 3
      name: "Shirt"
      equip { slot: SLOT_BODY }
      look {
        parts {
          shape: SHAPE_BALL
          bone: "Spine2"
          size { x: 0.1 y: 0.1 z: 0.1 }
        }
      }
    }
  )pb");
  ASSERT_TRUE(items.ok()) << items.status();
  for (const uint32_t id : {1, 2}) {
    const nanommo::items::Look& look = items->by_id.at(id).look();
    ASSERT_EQ(look.parts_size(), 2);
    EXPECT_EQ(look.parts(0).surface(), nanommo::figures::LEATHER);
    EXPECT_EQ(look.parts(1).surface(), nanommo::figures::STEEL);
  }
  EXPECT_EQ(items->by_id.at(3).look().parts(0).surface(),
            nanommo::figures::CLOTH);
}

TEST(Content, CutsAnItemLikeOneThatIsCutItself) {
  const auto cut = [](int second, int third) {
    return nanommo::ParseItems(absl::Substitute(
        R"(items {
             id: 1 name: "Shirt" equip { slot: SLOT_BODY }
             look {
               parts {
                 shape: SHAPE_BALL bone: "Spine2"
                 size { x: 0.1 y: 0.1 z: 0.1 } color: 0x112233FF
               }
             }
           }
           items {
             id: 2 name: "Gown" equip { slot: SLOT_BODY } look { cut: $0 }
           }
           items {
             id: 3 name: "Livery" equip { slot: SLOT_BODY }
             look { cut: $1 dyes { from: 0x112233FF to: 0xAA0000FF } }
           })",
        second, third));
  };
  const absl::StatusOr<nanommo::ItemTable> items = cut(1, 2);
  ASSERT_TRUE(items.ok()) << items.status();
  const nanommo::items::Look& livery = items->by_id.at(3).look();
  ASSERT_EQ(livery.parts_size(), 1);
  EXPECT_EQ(livery.parts(0).color(), 0xAA0000FF);
  EXPECT_EQ(cut(3, 1).status().message(),
            "the Gown is cut like item 3, which can't be copied");
}

TEST(Content, PutsEachBaseOnTheFieldInEveryWorld) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Land& field = nanommo::Lands()[nanommo::BattleLand()];
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain campus(
        seed + field.seed,
        nanommo::ShapeOf(content.world, nanommo::BattleLand()));
    for (const nanommo::campus::Base& base : content.campus.bases()) {
      EXPECT_TRUE(
          campus.Walkable(*nanommo::BaseOf(content.campus, base.faction())))
          << "faction " << base.faction() << " on seed " << seed;
    }
  }
}

TEST(Content, RefusesBasesThatDontAddUp) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(nanommo::CheckContent(content).ok());

  nanommo::Content baseless = content;
  baseless.campus.mutable_bases()->RemoveLast();
  EXPECT_EQ(nanommo::CheckContent(baseless).message(),
            "Victoria has no base in Campus Martius");
  nanommo::Content stranger = content;
  stranger.campus.add_bases()->set_faction(4);
  EXPECT_EQ(nanommo::CheckContent(stranger).message(),
            "Campus Martius has a base for a faction 4 that isn't in the "
            "factions file");
  nanommo::Content woods = content;
  woods.campus.mutable_bases(0)->set_z(-160.0f);
  EXPECT_EQ(nanommo::CheckContent(woods).message(),
            "Concordia's base in Campus Martius is past its field");
}

TEST(Content, PutsEachStandardOnTheFieldInEveryWorld) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Land& field = nanommo::Lands()[nanommo::BattleLand()];
  EXPECT_EQ(content.campus.points_size(), 4);
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain campus(
        seed + field.seed,
        nanommo::ShapeOf(content.world, nanommo::BattleLand()));
    for (const nanommo::campus::Point& point : content.campus.points()) {
      EXPECT_TRUE(campus.Walkable(nanommo::Position{
          .x = point.x(), .z = point.z(), .storey = point.storey()}))
          << "the " << point.name() << " on seed " << seed;
    }
  }
}

TEST(Content, RefusesStandardsThatDontAddUp) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(nanommo::CheckContent(content).ok());

  nanommo::Content woods = content;
  woods.campus.mutable_points(0)->set_x(160.0f);
  EXPECT_EQ(nanommo::CheckContent(woods).message(),
            "Campus Martius's Eagle is past its field");
  nanommo::Content unknown = content;
  unknown.campus.mutable_points(1)->set_warden(99);
  EXPECT_EQ(nanommo::CheckContent(unknown).message(),
            "Campus Martius's Wolf has a warden 99 that isn't in the monsters "
            "file");
  nanommo::Content small = content;
  small.campus.mutable_points(2)->set_guardian(1);
  EXPECT_EQ(nanommo::CheckContent(small).message(),
            "Campus Martius's Horse has a guardian, the Skeleton, that isn't a "
            "boss");
  nanommo::Content crowded = content;
  crowded.campus.mutable_points(3)->set_guardian(4);
  EXPECT_EQ(nanommo::CheckContent(crowded).message(),
            "Campus Martius's Boar has a guardian, the Bone Colossus, that "
            "calls up adds");
  nanommo::Content open = content;
  open.campus.mutable_points(0)->set_barrier(7);
  EXPECT_EQ(nanommo::CheckContent(open).message(),
            "Campus Martius's Eagle has a barrier 7 that isn't one");
}

TEST(Content, RefusesABroodThatDoesntAddUp) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::campus::Brood& brood = *content.campus.mutable_brood();
  brood.set_kind(6);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Campus Martius's brood is of kind 6, which isn't in the monsters "
            "file or is a boss");
  brood.set_kind(1);
  brood.set_count(brood.most() + 1);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Campus Martius's brood needs a count of 1 to `most`, and times "
            "over 0");
}

TEST(Content, PutsFiveTowersInEachFortInEveryWorld) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Land& field = nanommo::Lands()[nanommo::BattleLand()];
  std::map<uint32_t, int> below;
  std::map<uint32_t, int> above;
  for (const nanommo::campus::Tower& tower : content.campus.towers()) {
    ++(tower.storey() == 0 ? below : above)[tower.faction()];
  }
  EXPECT_EQ(below, (std::map<uint32_t, int>{{1, 2}, {2, 2}, {3, 2}}));
  EXPECT_EQ(above, (std::map<uint32_t, int>{{1, 3}, {2, 3}, {3, 3}}));
  const nanommo::Canyons forts =
      nanommo::ShapeOf(content.world, nanommo::BattleLand()).canyons;
  for (const nanommo::campus::Tower& tower : content.campus.towers()) {
    const nanommo::Position home =
        *nanommo::BaseOf(content.campus, tower.faction());
    const auto fort =
        std::ranges::find_if(forts.courts, [&](const auto& court) {
          return court.yard && court.Away(nanommo::PlaceOf(home)) < 0.0f;
        });
    ASSERT_NE(fort, forts.courts.end());
    EXPECT_LT(fort->Away({.x = tower.x(), .z = tower.z()}), -4.0f);
  }
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain campus(
        seed + field.seed,
        nanommo::ShapeOf(content.world, nanommo::BattleLand()));
    for (const nanommo::campus::Tower& tower : content.campus.towers()) {
      EXPECT_TRUE(campus.Walkable(nanommo::Position{
          .x = tower.x(), .z = tower.z(), .storey = tower.storey()}))
          << "the tower at " << tower.x() << ", " << tower.z() << " on seed "
          << seed;
    }
  }
}

TEST(Content, LeadsFromEachBaseToEachStandardAndBackInEveryWorld) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Land& field = nanommo::Lands()[nanommo::BattleLand()];
  for (const uint32_t seed : {1, 2}) {
    const nanommo::Terrain campus(
        seed + field.seed,
        nanommo::ShapeOf(content.world, nanommo::BattleLand()));
    nanommo::Paths paths(campus);
    for (const nanommo::campus::Base& base : content.campus.bases()) {
      const nanommo::Position home =
          *nanommo::BaseOf(content.campus, base.faction());
      for (const nanommo::campus::Point& point : content.campus.points()) {
        const nanommo::Position standard{
            .x = point.x(), .z = point.z(), .storey = point.storey()};
        const std::vector<nanommo::Position> path =
            paths.Route(campus, home, standard);
        ASSERT_FALSE(path.empty());
        EXPECT_EQ(path.back(), standard)
            << base.faction() << " to the " << point.name();
        for (const nanommo::Position& at : path) {
          EXPECT_LT(campus.Height(at.x.metres(), at.z.metres()), 4.0f);
        }
        const std::vector<nanommo::Position> back =
            paths.Route(campus, standard, home);
        ASSERT_FALSE(back.empty());
        EXPECT_EQ(back.back(), home)
            << "the " << point.name() << " to " << base.faction();
      }
      EXPECT_FALSE(campus.Walkable(1.2f * base.x(), 1.2f * base.z()));
    }
  }
}

TEST(Content, RefusesTowersThatDontAddUp) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(nanommo::CheckContent(content).ok());

  nanommo::Content nobodys = content;
  nobodys.campus.mutable_towers(0)->set_faction(9);
  EXPECT_EQ(nanommo::CheckContent(nobodys).message(),
            "Campus Martius has a tower for a faction 9 that isn't in the "
            "factions file");
  nanommo::Content woods = content;
  woods.campus.mutable_towers(0)->set_z(-160.0f);
  EXPECT_EQ(nanommo::CheckContent(woods).message(),
            "Concordia's tower at 12, -160 is past Campus Martius's field");
  nanommo::Content unknown = content;
  unknown.campus.mutable_towers(0)->set_kind(99);
  EXPECT_EQ(nanommo::CheckContent(unknown).message(),
            "Concordia's tower at 12, -101 is a kind 99 that isn't in the "
            "monsters file");
  nanommo::Content skeleton = content;
  skeleton.campus.mutable_towers(0)->set_kind(1);
  EXPECT_EQ(nanommo::CheckContent(skeleton).message(),
            "Concordia's tower at 12, -101 is a Skeleton, which isn't a tower");
}

TEST(Content, RefusesQuestsThatDontAddUp) {
  EXPECT_TRUE(nanommo::ParseQuests(R"pb(quests {
                                          id: 1
                                          name: "Bones"
                                          giver: 1
                                          kill { monster: 1 count: 3 }
                                          prizes { item: 2 count: 2 }
                                        })pb")
                  .ok());
  EXPECT_EQ(nanommo::ParseQuests(R"pb(quests {
                                        id: 1
                                        name: "Bones"
                                        kill { monster: 1 count: 3 }
                                      })pb")
                .status()
                .message(),
            "the Bones has no giver");
  EXPECT_EQ(nanommo::ParseQuests(R"pb(quests {
                                        id: 1
                                        name: "Bones"
                                        giver: 1
                                        kill { monster: 1 }
                                      })pb")
                .status()
                .message(),
            "the Bones has 0 goals, where it takes one of kill, meet and "
            "visit");
  EXPECT_EQ(nanommo::ParseQuests(R"pb(quests {
                                        id: 1
                                        name: "Bones"
                                        giver: 1
                                        kill { monster: 1 count: 3 }
                                        prizes { item: 2 }
                                      })pb")
                .status()
                .message(),
            "the Bones gives none of item 2");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.quests.at(1).set_giver(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Webs by the Road has a giver 99 that isn't in the NPCs file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.quests.at(1).mutable_kill()->set_monster(99);
  EXPECT_EQ(
      nanommo::CheckContent(content).message(),
      "the Webs by the Road asks for a monster 99 that isn't in the monsters "
      "file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.quests.at(1).mutable_prizes(0)->set_item(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Webs by the Road gives an item 99 that isn't in the items "
            "file");
}

TEST(Content, RefusesPeopleToMeetThatDontAddUp) {
  const auto told = [](std::string_view goal) {
    return nanommo::ParseQuests(
        absl::StrCat("quests { id: 1 name: \"Faces\" giver: 1 ", goal, " }"));
  };
  constexpr char kGuard[] = "meet { npc: 1 text: \"Hello!\" } ";
  EXPECT_TRUE(told(kGuard).ok());
  EXPECT_EQ(told(absl::StrCat(kGuard, "kill { monster: 1 count: 3 }"))
                .status()
                .message(),
            "the Faces has 2 goals, where it takes one of kill, meet and "
            "visit");
  EXPECT_EQ(told(absl::StrCat(kGuard, kGuard)).status().message(),
            "the Faces asks for NPC 1 twice");
  EXPECT_EQ(told("meet { npc: 1 }").status().message(),
            "the Faces has no text for NPC 1");
  const auto page = [](std::size_t bytes) {
    return absl::StrCat("meet { npc: 1 text: \"", std::string(bytes, 'a'),
                        "\" }");
  };
  EXPECT_TRUE(told(page(nanommo::kMostPage)).ok());
  EXPECT_EQ(told(page(nanommo::kMostPage + 1)).status().message(),
            "the Faces has a page of 301 bytes for NPC 1, which takes 1 to "
            "300");
  std::string crowd;
  for (int npc = 1; npc <= 33; ++npc) {
    absl::StrAppend(&crowd, "meet { npc: ", npc, " text: \"Hello!\" } ");
  }
  EXPECT_EQ(told(crowd).status().message(),
            "the Faces asks for more than 32 people or places");
}

TEST(Content, RefusesPlacesToVisitThatDontAddUp) {
  const auto sent = [](std::string_view fields) {
    return nanommo::ParseQuests(absl::StrCat(
        "quests { id: 1 name: \"Walk\" giver: 1 visit { x: 5 z: 6 ", fields,
        " } }"));
  };
  EXPECT_TRUE(sent("land: \"Meadows\" where: \"the mill\"").ok());
  EXPECT_EQ(sent("land: \"Meadows\"").status().message(),
            "the Walk has a place to visit at 5, 6 without a land or where");
  EXPECT_EQ(sent("where: \"the mill\"").status().message(),
            "the Walk has a place to visit at 5, 6 without a land or where");
  EXPECT_EQ(sent("land: \"Meadows\" where: \"the mill\" radius: -1")
                .status()
                .message(),
            "the Walk has a radius of -1 m for the mill");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::quests::Quest& walk = content.quests.at(1);
  walk.clear_kill();
  nanommo::quests::Visit& mill = *walk.add_visit();
  mill.set_land("Meadows");
  mill.set_where("the mill");
  EXPECT_EQ(nanommo::CheckContent(content), absl::OkStatus());
  walk.set_land("Meadows");
  EXPECT_EQ(nanommo::CheckContent(content), absl::OkStatus());
  mill.set_land("Ashlands");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Webs by the Road asks to visit the mill in the Ashlands, "
            "outside its land");
  mill.set_land("Atlantis");
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "the Webs by the Road asks to visit the mill in a land called "
            "Atlantis, which isn't in the world");
}

TEST(Content, RefusesPeopleWhoArentWhereAQuestIs) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(nanommo::CheckContent(content).ok());
  constexpr uint32_t kFirst = 4;
  nanommo::Content unknown = content;
  unknown.quests.at(kFirst).mutable_meet(1)->set_npc(99);
  EXPECT_EQ(nanommo::CheckContent(unknown).message(),
            "the New in Kindlewick asks to meet an NPC 99 that isn't in the "
            "NPCs file");
  nanommo::Content away = content;
  away.quests.at(kFirst).set_land("Ashlands");
  EXPECT_EQ(nanommo::CheckContent(away).message(),
            "the New in Kindlewick asks to meet the Guard, who doesn't stand "
            "in Ashlands");
  nanommo::Content lost = content;
  for (nanommo::npcs::Spawn& spawn : lost.npcs.spawns) {
    spawn.clear_where();
  }
  EXPECT_EQ(nanommo::CheckContent(lost).message(),
            "the New in Kindlewick asks to meet the Storyteller, whose spawn "
            "has no where");
}

TEST(Content, ANewPlayerStartsWithAQuest) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_EQ(std::ranges::count_if(
                content.quests,
                [](const auto& quest) { return quest.second.starts(); }),
            1);
}

TEST(Content, RefusesRecipesThatDontAddUp) {
  constexpr char kTakes[] = "inputs { item: 3 count: 12 } ";
  constexpr char kMakes[] = "output { item: 12 count: 1 } ";
  const auto carve = [](std::string_view fields) {
    return nanommo::ParseRecipes(
        absl::StrCat("recipes { id: 1 name: \"Carve\" ", fields, " }"));
  };
  EXPECT_TRUE(carve(absl::StrCat(kTakes, kMakes, "seconds: 5 level: 1")).ok());
  EXPECT_EQ(
      carve(absl::StrCat(kTakes, kMakes, "seconds: 5")).status().message(),
      "Carve has no level");
  EXPECT_EQ(carve(absl::StrCat(kTakes, kMakes, "level: 1")).status().message(),
            "Carve takes no time");
  EXPECT_EQ(
      carve(absl::StrCat(kMakes, "seconds: 5 level: 1")).status().message(),
      "Carve takes nothing");
  EXPECT_EQ(
      carve(absl::StrCat("inputs { item: 3 } ", kMakes, "seconds: 5 level: 1"))
          .status()
          .message(),
      "Carve takes none of item 3");
  EXPECT_EQ(
      carve(absl::StrCat(kTakes, "output { item: 12 } seconds: 5 level: 1"))
          .status()
          .message(),
      "Carve makes none of item 12");

  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.recipes.at(2).mutable_inputs(0)->set_item(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Bind a Bone Sword takes an item 99 that isn't in the items file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.recipes.at(2).mutable_output()->set_item(99);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Bind a Bone Sword makes an item 99 that isn't in the items file");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.recipes.at(2).mutable_inputs(1)->set_count(50);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  content.recipes.at(2).mutable_inputs(1)->set_count(51);
  EXPECT_EQ(
      nanommo::CheckContent(content).message(),
      "Bind a Bone Sword takes 51 of the Bone, which don't fit in a slot");
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.recipes.at(2).mutable_output()->set_count(2);
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "Bind a Bone Sword makes 2 of the Bone Sword, which don't fit in a "
            "slot");
}

TEST(Content, RefusesSkillsThatDontAddUp) {
  EXPECT_TRUE(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" level: 1 "
                                   "effect { cast_ms: 900 hit_ms: 300 } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" "
                                 "effect { cast_ms: 900 hit_ms: 300 } }")
                .status()
                .message(),
            "the Kick has no level");
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" level: 1 "
                                 "effect { cast_ms: 300 hit_ms: 900 } }")
                .status()
                .message(),
            "the Kick lands after it's over");
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Spin\" level: 1 "
                                 "effect { cast_ms: 900 blows { at_ms: 600 } "
                                 "blows { at_ms: 300 } } }")
                .status()
                .message(),
            "the Spin's blows go back in time");
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Spin\" level: 1 "
                                 "effect { cast_ms: 900 blows { at_ms: 300 } "
                                 "blows { at_ms: 1200 } } }")
                .status()
                .message(),
            "the Spin lands a blow after it's over");
  EXPECT_TRUE(nanommo::ParseSkills("skills { id: 1 name: \"Dash\" level: 1 "
                                   "effect { cast_ms: 900 strides { at_ms: 300 "
                                   "} strides { at_ms: 600 ahead: 4 } } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Dash\" level: 1 "
                                 "effect { cast_ms: 900 strides { at_ms: 600 } "
                                 "strides { at_ms: 300 ahead: 4 } } }")
                .status()
                .message(),
            "the Dash's strides go back in time");
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Dash\" level: 1 "
                                 "effect { cast_ms: 900 strides { at_ms: 300 } "
                                 "strides { at_ms: 1200 ahead: 4 } } }")
                .status()
                .message(),
            "the Dash takes a stride after it's over");
  EXPECT_EQ(nanommo::ParseSkills("starting: 2 skills { id: 1 name: \"Kick\" "
                                 "level: 1 effect { cast_ms: 900 } }")
                .status()
                .message(),
            "there's no skill 2 to start with");
}

TEST(Content, RefusesMovesThatDontAddUp) {
  EXPECT_TRUE(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" level: 1 "
                                   "effect { cast_ms: 900 hit_ms: 300 } "
                                   "look { move { keys { at_ms: 200 } "
                                   "keys { at_ms: 900 } } } }")
                  .ok());
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" level: 1 "
                                 "effect { cast_ms: 900 hit_ms: 300 } "
                                 "look { move { keys { at_ms: 500 } "
                                 "keys { at_ms: 200 } } } }")
                .status()
                .message(),
            "the Kick's move goes back in time");
  EXPECT_EQ(nanommo::ParseSkills("skills { id: 1 name: \"Kick\" level: 1 "
                                 "effect { cast_ms: 900 hit_ms: 300 } "
                                 "look { move { keys { at_ms: 200 } "
                                 "keys { at_ms: 1000 } } } }")
                .status()
                .message(),
            "the Kick's move runs on after it's over");

  const auto kick = [](const std::string& look) {
    return nanommo::ParseSkills(
        absl::StrCat("skills { id: 1 name: \"Kick\" level: 1 "
                     "effect { cast_ms: 900 hit_ms: 300 } look { ",
                     look, " } }"));
  };
  const std::string twice =
      "move { keys { at_ms: 200 } "
      "keys { at_ms: 300 repeat { last: 2 times: 1 every_ms: 600 } } } ";
  const auto repeated = kick(twice);
  ASSERT_TRUE(repeated.ok()) << repeated.status();
  EXPECT_EQ(repeated->by_id.at(1).look().move().keys_size(), 4);
  EXPECT_EQ(kick(absl::StrReplaceAll(twice, {{"last: 2", "last: 3"}}))
                .status()
                .message(),
            "the Kick's move repeats more than it has");
  EXPECT_TRUE(kick(twice + "variants { keys { at_ms: 900 } }").ok());
  EXPECT_EQ(kick(twice + "variants { keys { at_ms: 800 } }").status().message(),
            "the Kick has a move of 900 ms and a variant of 800 ms");
}

TEST(Content, GivesEveryoneTheSwing) {
  const auto skills = nanommo::ParseSkills(
      "attack: 2 skills { id: 2 name: \"Strike\" level: 1 "
      "effect { weapon: true } }");
  ASSERT_TRUE(skills.ok());
  EXPECT_EQ(skills->attack, 2u);
  EXPECT_TRUE(skills->starting.contains(2));
  EXPECT_EQ(nanommo::ParseSkills("attack: 3 skills { id: 2 name: \"Strike\" "
                                 "level: 1 effect { weapon: true } }")
                .status()
                .message(),
            "there's no skill 3 to swing with");
}
