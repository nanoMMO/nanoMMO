#include "common/content/graph.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "gtest/gtest.h"
#include "smollergraph/graph.h"

#include "common/content/content.h"

namespace nanommo {
namespace {
Content GamesContent() {
  absl::StatusOr<Content> content = ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(content.ok()) << content.status();
  return *std::move(content);
}

void StopSelling(Content& content, const std::set<std::string>& names) {
  for (auto& [id, kind] : content.npcs.kinds) {
    auto* sells = kind.mutable_sells();
    sells->erase(
        std::remove_if(sells->begin(), sells->end(),
                       [&](const npcs::Ware& ware) {
                         return names.contains(
                             content.items.by_id.at(ware.item()).name());
                       }),
        sells->end());
  }
}

std::vector<std::string> Problems(const Content& content) {
  smollergraph::Graph graph;
  if (absl::Status added = AddContentGraph(content, graph); !added.ok()) {
    return {std::string(added.message())};
  }
  absl::StatusOr<std::vector<std::string>> lines = Unreachable(graph);
  if (!lines.ok()) return {std::string(lines.status().message())};
  absl::StatusOr<std::vector<std::string>> cycles = Cycles(graph);
  if (!cycles.ok()) return {std::string(cycles.status().message())};
  lines->insert(lines->end(), cycles->begin(), cycles->end());
  return *std::move(lines);
}

TEST(ContentGraph, ANewPlayerCanReachAllOfTheGame) {
  EXPECT_EQ(Problems(GamesContent()), std::vector<std::string>{});
}

TEST(ContentGraph, FindsAQuestNobodyCanTake) {
  Content content = GamesContent();
  std::erase_if(content.npcs.spawns, [&](const npcs::Spawn& spawn) {
    return content.npcs.kinds.at(spawn.kind()).name() == "Guard";
  });
  EXPECT_EQ(Problems(content),
            (std::vector<std::string>{
                "Guard, an NPC",
                "Webs by the Road, a quest",
                "What Walks in Circles, a quest",
                "New in Kindlewick asks for the Guard, which no new player can "
                "reach",
                "Two Squares asks for the Guard, which no new player can reach",
            }));
}

TEST(ContentGraph, FindsAFactionNobodyCanJoin) {
  Content content = GamesContent();
  StopSelling(content, {"Victoria Boots", "Victoria Breastplate",
                        "Victoria Cloak", "Victoria Leg Plates"});
  std::erase_if(content.npcs.spawns, [&](const npcs::Spawn& spawn) {
    return content.npcs.kinds.at(spawn.kind()).name() == "Herald of Victoria";
  });
  // The giver has to stand in the land of the quest.
  std::erase_if(content.quests, [](const auto& quest) {
    return quest.second.name() == "Torches in the Pasture";
  });
  EXPECT_EQ(CheckContent(content), absl::OkStatus());
  EXPECT_EQ(Problems(content), (std::vector<std::string>{
                                   "Herald of Victoria, an NPC",
                                   "Victoria Boots, an item",
                                   "Victoria Breastplate, an item",
                                   "Victoria Cloak, an item",
                                   "Victoria Leg Plates, an item",
                                   "Victoria, a faction",
                               }));
}

TEST(ContentGraph, FindsALandNobodyFightsIn) {
  Content content = GamesContent();
  content.campus.clear_bases();
  EXPECT_EQ(Problems(content), (std::vector<std::string>{
                                   "Campus Martius, a land",
                                   "Barrier, a monster",
                                   "Guardian, a monster",
                                   "Small Guardian, a monster",
                                   "Tower, a monster",
                                   "Warden of Mars, a monster",
                               }));
}

TEST(ContentGraph, FindsAQuestNobodyCanFinish) {
  Content content = GamesContent();
  std::erase_if(content.monsters.camps, [&](const monsters::Camps& camps) {
    return content.monsters.kinds.at(camps.kind()).name() == "Wildcat";
  });
  EXPECT_EQ(Problems(content),
            (std::vector<std::string>{
                "Wildcat, a monster",
                "Pounce, a skill",
                "Torches in the Pasture asks for the Wildcat, which no new "
                "player can reach",
            }));
}

TEST(ContentGraph, FindsAPlaceToVisitNobodyCanReach) {
  Content content = GamesContent();
  quests::Quest& webs = content.quests.at(1);
  webs.clear_kill();
  webs.add_visit()->set_land("Meadows");
  webs.add_visit()->set_land("Meadows");
  EXPECT_EQ(Problems(content), std::vector<std::string>{});
  content.campus.clear_bases();
  webs.add_visit()->set_land("Campus Martius");
  EXPECT_TRUE(std::ranges::contains(
      Problems(content),
      "Webs by the Road asks for the Campus Martius, which no new player can "
      "reach"));
}

TEST(ContentGraph, FindsAClothNoFactionDressesIn) {
  Content content = GamesContent();
  StopSelling(content, {"Concordia Cloak"});
  content.factions.at(1).mutable_uniform()->RemoveLast();
  EXPECT_EQ(Problems(content),
            std::vector<std::string>{"Concordia Cloak, an item"});
}

TEST(ContentGraph, FindsAUniformThatItsHeraldAloneWears) {
  Content content = GamesContent();
  StopSelling(content, {"Concordia Gambeson"});
  auto* uniform = content.factions.at(1).mutable_uniform();
  uniform->erase(uniform->begin());
  EXPECT_EQ(Problems(content),
            std::vector<std::string>{"Concordia Gambeson, an item"});
}

TEST(ContentGraph, FindsACostumeNobodyWears) {
  Content content = GamesContent();
  StopSelling(content, {"Wool Smock"});
  for (auto& [id, kind] : content.npcs.kinds) {
    if (kind.name() == "Villager") kind.mutable_look()->clear_wearing();
  }
  EXPECT_EQ(Problems(content), std::vector<std::string>{"Wool Smock, an item"});
}

TEST(ContentGraph, FindsAnItemNothingGives) {
  Content content = GamesContent();
  for (auto& [id, kind] : content.monsters.kinds) {
    auto* loot = kind.mutable_loot();
    loot->erase(
        std::remove_if(loot->begin(), loot->end(),
                       [&](const monsters::Drop& drop) {
                         return content.items.by_id.at(drop.item()).name() ==
                                "Leather Cap";
                       }),
        loot->end());
  }
  EXPECT_EQ(Problems(content), std::vector<std::string>{});
  StopSelling(content, {"Leather Cap"});
  EXPECT_EQ(Problems(content),
            std::vector<std::string>{"Leather Cap, an item"});
}

TEST(ContentGraph, ARecipeNeedsAllItTakes) {
  Content content = GamesContent();
  StopSelling(content, {"Bone Sword"});
  content.items.by_id[99].set_id(99);
  content.items.by_id[99].set_name("Silver Ingot");
  recipes::ItemCount* ingot = content.recipes.at(2).add_inputs();
  ingot->set_item(99);
  ingot->set_count(1);
  EXPECT_EQ(CheckContent(content), absl::OkStatus());
  EXPECT_EQ(Problems(content), (std::vector<std::string>{
                                   "Bone Sword, an item",
                                   "Silver Ingot, an item",
                                   "Bind a Bone Sword, a recipe",
                                   "Edge an Ash Blade with Obsidian, a recipe",
                                   "Forge a Battle Axe, a recipe",
                                   "Forge a War Hammer, a recipe",
                                   "Temper an Ash Blade, a recipe",
                               }));

  monsters::Drop* drop = content.monsters.kinds.at(1).add_loot();
  drop->set_item(99);
  drop->set_chance(0.1f);
  EXPECT_EQ(Problems(content), std::vector<std::string>{});
}

TEST(ContentGraph, AResourceNeedsItsTool) {
  Content content = GamesContent();
  StopSelling(content, {"Pickaxe", "Quartz Pickaxe", "Quartz Shard"});
  content.recipes.erase(26);
  EXPECT_EQ(CheckContent(content), absl::OkStatus());
  const std::vector<std::string> problems = Problems(content);
  for (const char* missing :
       {"Pickaxe, an item", "Quartz Shard, an item",
        "Quartz Cluster, a resource", "Swing a Pickaxe, a skill",
        "Set a Crystal Sword, a recipe"}) {
    EXPECT_TRUE(std::ranges::contains(problems, missing)) << missing;
  }
  EXPECT_FALSE(std::ranges::contains(problems, "Foxglove, an item"));
}

TEST(ContentGraph, RefusesAnItemThatGoesBackIntoItself) {
  Content content = GamesContent();
  recipes::Recipe& breaks = content.recipes[99];
  breaks.set_id(99);
  breaks.set_name("Break a Bone Sword");
  recipes::ItemCount* sword = breaks.add_inputs();
  sword->set_item(13);
  sword->set_count(1);
  breaks.mutable_output()->set_item(4);
  breaks.mutable_output()->set_count(1);
  EXPECT_EQ(Problems(content), std::vector<std::string>{});

  breaks.mutable_output()->set_item(3);
  breaks.mutable_output()->set_count(20);
  EXPECT_EQ(CheckContent(content), absl::OkStatus());
  EXPECT_EQ(Problems(content),
            (std::vector<std::string>{
                "Bone leads back to Bone: (Bone)-[:INTO]->(Bind a Bone "
                "Sword)-[:MAKES]->(Bone Sword)-[:INTO]->(Break a Bone "
                "Sword)-[:MAKES]->(Bone)",
                "Bone Sword leads back to Bone Sword: (Bone Sword)-[:INTO]->"
                "(Break a Bone Sword)-[:MAKES]->(Bone)-[:INTO]->(Bind a Bone "
                "Sword)-[:MAKES]->(Bone Sword)",
            }));
}

TEST(ContentGraph, RefusesTwoThingsWithOneName) {
  Content content = GamesContent();
  content.items.by_id.begin()->second.set_name("Guard");
  EXPECT_EQ(Problems(content),
            std::vector<std::string>{"two things are called Guard"});
}

}  // namespace
}  // namespace nanommo
