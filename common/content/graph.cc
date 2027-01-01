#include "common/content/graph.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "smollergraph/graph.h"
#include "smollergraph/plan.h"

#include "common/content/world.h"

namespace nanommo {
namespace {

// Relationships where one edge is enough. Craft() handles INTO, CATCHES and
// GROWS.
constexpr std::string_view kWays =
    "STARTS_IN|STARTS_WITH|KNOWS|GATE|SPAWNS|STANDS|DROPS|SUMMONS|SWINGS|"
    "GIVES|REWARDS|TEACHES|SELLS|NEXT|CRAFTS|MAKES|ENLISTS|DRESSES|FIGHTS_IN|"
    "FISHES|HARVESTS|YIELDS|POSES|WEARS";

struct Kind {
  std::string_view label;
  std::string_view called;
};
constexpr Kind kKinds[] = {
    {"Land", "a land"},         {"Monster", "a monster"},
    {"Npc", "an NPC"},          {"Quest", "a quest"},
    {"Item", "an item"},        {"Skill", "a skill"},
    {"Recipe", "a recipe"},     {"Faction", "a faction"},
    {"Resource", "a resource"},
};

class Builder {
 public:
  explicit Builder(smollergraph::Graph& graph) : graph_(graph) {}

  // Names are unique in the graph, and a duplicate would merge two nodes.
  void Node(std::string_view name, std::string_view label) {
    if (!status_.ok()) return;
    if (name.size() > smollergraph::Graph::kMaxName) {
      status_ = absl::InvalidArgumentError(
          absl::StrCat("the name ", name, " is too long for a node"));
    } else if (graph_.Find(name)) {
      status_ = absl::InvalidArgumentError(
          absl::StrCat("two things are called ", name));
    } else {
      graph_.SetLabel(graph_.AddNode(name), label);
    }
  }

  void Relationship(std::string_view from, std::string_view type,
                    std::string_view to) {
    if (!status_.ok()) return;
    const std::optional<smollergraph::NodeId> start = graph_.Find(from);
    const std::optional<smollergraph::NodeId> end = graph_.Find(to);
    if (!start || !end) {
      status_ = absl::NotFoundError(
          absl::StrCat("nothing is called ", start ? to : from));
      return;
    }
    graph_.AddRelationship(*start, type, *end);
  }

  const absl::Status& status() const { return status_; }

 private:
  smollergraph::Graph& graph_;
  absl::Status status_;
};

// Clothes that tell an NPC's trade and give no stat. Players see them without a
// way to get them.
bool IsCostume(const items::Item& item) {
  const items::Slot slot = item.equip().slot();
  return (slot == items::SLOT_HEAD || slot == items::SLOT_BODY) &&
         item.equip().modifiers().empty() && item.rolls().empty();
}

std::set<std::string> Names(const smollergraph::Result& result) {
  std::set<std::string> names;
  for (const std::vector<smollergraph::Cell>& row : result.rows) {
    const std::optional<smollergraph::Value>& name = row[0].value;
    if (name) names.insert(smollergraph::ValueText(*name));
  }
  return names;
}

std::string Text(const smollergraph::Cell& cell) {
  return cell.value ? smollergraph::ValueText(*cell.value) : "";
}

// Names of the nodes with this label that are reachable from the new player.
absl::StatusOr<std::set<std::string>> Reached(const smollergraph::Graph& graph,
                                              std::string_view label) {
  absl::StatusOr<smollergraph::Result> reached = smollergraph::Execute(
      graph,
      absl::StrCat("MATCH p = shortestPath((s {name: '", kNewPlayer,
                   "'})-[:", kWays, "*]->(x:", label, ")) RETURN x.name"));
  if (!reached.ok()) return reached.status();
  return Names(*reached);
}

bool Overlap(const std::set<std::string>& some,
             const std::set<std::string>& others) {
  return std::ranges::any_of(some, [&others](const std::string& name) {
    return others.contains(name);
  });
}

/// Items with a rod, and those with the tool of each resource that takes one.
struct Tools {
  std::set<std::string> rods;
  std::map<std::string, std::set<std::string>> by_resource;
};

// Lands by what is in them, such as an item that is caught.
absl::StatusOr<std::map<std::string, std::set<std::string>>> LandsWith(
    const smollergraph::Graph& graph, std::string_view type) {
  absl::StatusOr<smollergraph::Result> found = smollergraph::Execute(
      graph,
      absl::StrCat("MATCH (l:Land)-[:", type, "]->(x) RETURN x.name, l.name"));
  if (!found.ok()) return found.status();
  std::map<std::string, std::set<std::string>> lands;
  for (const std::vector<smollergraph::Cell>& row : found->rows) {
    lands[Text(row[0])].insert(Text(row[1]));
  }
  return lands;
}

// Runs to a fixed point, since an output can be an input of another recipe.
absl::Status Craft(const smollergraph::Graph& graph, const Tools& tools,
                   Builder& add) {
  absl::StatusOr<smollergraph::Result> inputs = smollergraph::Execute(
      graph, "MATCH (i:Item)-[:INTO]->(r:Recipe) RETURN r.name, i.name");
  if (!inputs.ok()) return inputs.status();
  std::map<std::string, std::set<std::string>> takes;
  for (const std::vector<smollergraph::Cell>& row : inputs->rows) {
    takes[Text(row[0])].insert(Text(row[1]));
  }
  absl::StatusOr<std::map<std::string, std::set<std::string>>> catches =
      LandsWith(graph, "CATCHES");
  if (!catches.ok()) return catches.status();
  absl::StatusOr<std::map<std::string, std::set<std::string>>> grows =
      LandsWith(graph, "GROWS");
  if (!grows.ok()) return grows.status();
  while (true) {
    absl::StatusOr<std::set<std::string>> items = Reached(graph, "Item");
    if (!items.ok()) return items.status();
    absl::StatusOr<std::set<std::string>> lands = Reached(graph, "Land");
    if (!lands.ok()) return lands.status();
    std::vector<std::string> crafted;
    for (const auto& [recipe, needs] : takes) {
      if (std::ranges::includes(*items, needs)) crafted.push_back(recipe);
    }
    std::vector<std::string> caught;
    if (Overlap(tools.rods, *items)) {
      for (const auto& [item, in] : *catches) {
        if (Overlap(in, *lands)) caught.push_back(item);
      }
    }
    std::vector<std::string> harvested;
    for (const auto& [resource, in] : *grows) {
      const auto with = tools.by_resource.find(resource);
      if (Overlap(in, *lands) &&
          (with == tools.by_resource.end() || Overlap(with->second, *items))) {
        harvested.push_back(resource);
      }
    }
    if (crafted.empty() && caught.empty() && harvested.empty()) break;
    for (const std::string& recipe : crafted) {
      add.Relationship(kNewPlayer, "CRAFTS", recipe);
      takes.erase(recipe);
    }
    for (const std::string& item : caught) {
      add.Relationship(kNewPlayer, "FISHES", item);
      catches->erase(item);
    }
    for (const std::string& resource : harvested) {
      add.Relationship(kNewPlayer, "HARVESTS", resource);
      grows->erase(resource);
    }
  }
  return add.status();
}

}  // namespace

absl::Status AddContentGraph(const Content& content,
                             smollergraph::Graph& graph) {
  Builder add(graph);
  add.Node(kNewPlayer, "Player");
  for (const world::Land& land : content.world.lands()) {
    add.Node(land.name(), "Land");
  }
  for (const auto& [id, kind] : content.monsters.kinds) {
    add.Node(kind.name(), "Monster");
  }
  for (const auto& [id, kind] : content.npcs.kinds) {
    add.Node(kind.name(), "Npc");
  }
  for (const auto& [id, quest] : content.quests) {
    add.Node(quest.name(), "Quest");
  }
  for (const auto& [id, item] : content.items.by_id) {
    add.Node(item.name(), "Item");
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    add.Node(skill.name(), "Skill");
  }
  for (const auto& [id, recipe] : content.recipes) {
    add.Node(recipe.name(), "Recipe");
  }
  for (const auto& [id, faction] : content.factions) {
    add.Node(faction.name(), "Faction");
  }
  for (const auto& [id, resource] : content.resources) {
    add.Node(resource.name(), "Resource");
  }
  if (!add.status().ok()) return add.status();

  add.Relationship(kNewPlayer, "STARTS_IN", content.world.lands(0).name());
  for (const items::Stack& stack : content.items.starting) {
    add.Relationship(kNewPlayer, "STARTS_WITH",
                     content.items.by_id.at(stack.item()).name());
  }
  for (const uint32_t skill : content.skills.starting) {
    add.Relationship(kNewPlayer, "KNOWS",
                     content.skills.by_id.at(skill).name());
  }
  for (const world::Land& land : content.world.lands()) {
    for (const world::Gate& gate : land.gates()) {
      add.Relationship(land.name(), "GATE", gate.to());
    }
  }

  for (const world::Land& land : content.world.lands()) {
    for (const uint32_t kind : MonstersOf(content, land.name())) {
      add.Relationship(land.name(), "SPAWNS",
                       content.monsters.kinds.at(kind).name());
    }
    for (const uint32_t kind : NpcsOf(content, land.name())) {
      add.Relationship(land.name(), "STANDS",
                       content.npcs.kinds.at(kind).name());
    }
  }

  for (const auto& [id, kind] : content.monsters.kinds) {
    for (const monsters::Drop& drop : kind.loot()) {
      add.Relationship(kind.name(), "DROPS",
                       content.items.by_id.at(drop.item()).name());
    }
    if (kind.look().swing() != 0) {
      add.Relationship(kind.name(), "SWINGS",
                       content.skills.by_id.at(kind.look().swing()).name());
    }
    for (const monsters::Phase& phase : kind.phases()) {
      for (const monsters::Add& more : phase.adds()) {
        add.Relationship(kind.name(), "SUMMONS",
                         content.monsters.kinds.at(more.kind()).name());
      }
    }
  }

  std::set<uint32_t> heralds;
  for (const auto& [id, faction] : content.factions) {
    heralds.insert(faction.herald());
  }
  for (const auto& [id, kind] : content.npcs.kinds) {
    for (const uint32_t skill : kind.teaches()) {
      add.Relationship(kind.name(), "TEACHES",
                       content.skills.by_id.at(skill).name());
    }
    for (const npcs::Ware& ware : kind.sells()) {
      add.Relationship(kind.name(), "SELLS",
                       content.items.by_id.at(ware.item()).name());
    }
    // A herald wears the uniform that its faction gives to players.
    if (heralds.contains(id)) continue;
    for (const uint32_t worn : kind.look().wearing()) {
      const items::Item& item = content.items.by_id.at(worn);
      if (IsCostume(item)) {
        add.Relationship(kind.name(), "WEARS", item.name());
      }
    }
  }
  for (const auto& [id, faction] : content.factions) {
    add.Relationship(content.npcs.kinds.at(faction.herald()).name(), "ENLISTS",
                     faction.name());
    for (const uint32_t item : faction.uniform()) {
      add.Relationship(faction.name(), "DRESSES",
                       content.items.by_id.at(item).name());
    }
  }
  const std::string& battle =
      content.world.lands(BattleLandOf(content.world)).name();
  for (const campus::Base& base : content.campus.bases()) {
    add.Relationship(content.factions.at(base.faction()).name(), "FIGHTS_IN",
                     battle);
  }
  for (const auto& [id, quest] : content.quests) {
    add.Relationship(content.npcs.kinds.at(quest.giver()).name(), "GIVES",
                     quest.name());
    for (const quests::Prize& prize : quest.prizes()) {
      add.Relationship(quest.name(), "REWARDS",
                       content.items.by_id.at(prize.item()).name());
    }
    for (const quests::Meet& meet : quest.meet()) {
      add.Relationship(quest.name(), "ASKS_FOR",
                       content.npcs.kinds.at(meet.npc()).name());
    }
    if (quest.starts()) {
      add.Relationship(kNewPlayer, "STARTS_WITH", quest.name());
    }
    std::set<std::string> lands;
    for (const quests::Visit& visit : quest.visit()) {
      if (lands.insert(visit.land()).second) {
        add.Relationship(quest.name(), "ASKS_FOR", visit.land());
      }
    }
    if (quest.has_kill()) {
      add.Relationship(
          quest.name(), "ASKS_FOR",
          content.monsters.kinds.at(quest.kill().monster()).name());
    }
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    if (skill.next() != 0) {
      add.Relationship(skill.name(), "NEXT",
                       content.skills.by_id.at(skill.next()).name());
    }
  }

  for (const auto& [id, recipe] : content.recipes) {
    for (const recipes::ItemCount& input : recipe.inputs()) {
      add.Relationship(content.items.by_id.at(input.item()).name(), "INTO",
                       recipe.name());
    }
    add.Relationship(recipe.name(), "MAKES",
                     content.items.by_id.at(recipe.output().item()).name());
  }

  for (const world::Land& land : content.world.lands()) {
    for (const world::Biome& biome : content.world.biomes()) {
      if (biome.name() != land.biome()) continue;
      for (const world::Catch& caught : biome.catches()) {
        add.Relationship(land.name(), "CATCHES",
                         content.items.by_id.at(caught.item()).name());
      }
    }
  }
  Tools tools;
  for (const auto& [id, resource] : content.resources) {
    for (const resources::Growth& growth : resource.grows()) {
      for (const world::Land& land : content.world.lands()) {
        if (land.biome() == growth.biome()) {
          add.Relationship(land.name(), "GROWS", resource.name());
        }
      }
    }
    for (const resources::Produce& yield : resource.yields()) {
      add.Relationship(resource.name(), "YIELDS",
                       content.items.by_id.at(yield.item()).name());
    }
    add.Relationship(resource.name(), "POSES",
                     content.skills.by_id.at(resource.pose()).name());
    if (resource.tool().empty()) continue;
    std::set<std::string>& with = tools.by_resource[resource.name()];
    for (const auto& [number, item] : content.items.by_id) {
      if (item.tool().kind() == resource.tool()) with.insert(item.name());
    }
  }
  const skills::Fishing& fishing = content.skills.fishing;
  for (const auto& [id, item] : content.items.by_id) {
    if (!item.has_rod()) continue;
    tools.rods.insert(item.name());
    for (const uint32_t pose :
         {fishing.cast(), fishing.wait(), fishing.bite(), fishing.reel()}) {
      if (pose != 0) {
        add.Relationship(item.name(), "POSES",
                         content.skills.by_id.at(pose).name());
      }
    }
  }
  if (!add.status().ok()) return add.status();
  return Craft(graph, tools, add);
}

absl::StatusOr<std::vector<std::string>> Unreachable(
    const smollergraph::Graph& graph) {
  std::vector<std::string> lines;
  std::set<std::string> askable;
  for (const Kind& kind : kKinds) {
    absl::StatusOr<smollergraph::Result> all = smollergraph::Execute(
        graph, absl::StrCat("MATCH (x:", kind.label, ") RETURN x.name"));
    if (!all.ok()) return all.status();
    absl::StatusOr<std::set<std::string>> got = Reached(graph, kind.label);
    if (!got.ok()) return got.status();
    if (kind.label == "Monster" || kind.label == "Npc" ||
        kind.label == "Land") {
      askable.insert(got->begin(), got->end());
    }
    for (const std::string& name : Names(*all)) {
      if (!got->contains(name)) {
        lines.push_back(absl::StrCat(name, ", ", kind.called));
      }
    }
  }
  // A quest whose monster, person or land is out of reach can't be finished.
  absl::StatusOr<smollergraph::Result> asks = smollergraph::Execute(
      graph, "MATCH (q:Quest)-[:ASKS_FOR]->(m) RETURN q.name, m.name");
  if (!asks.ok()) return asks.status();
  for (const std::vector<smollergraph::Cell>& row : asks->rows) {
    const std::optional<smollergraph::Value>& quest = row[0].value;
    const std::optional<smollergraph::Value>& asked = row[1].value;
    if (!quest || !asked) continue;
    const std::string goal = smollergraph::ValueText(*asked);
    if (!askable.contains(goal)) {
      lines.push_back(absl::StrCat(smollergraph::ValueText(*quest),
                                   " asks for the ", goal,
                                   ", which no new player can reach"));
    }
  }
  return lines;
}

absl::StatusOr<std::vector<std::string>> Cycles(
    const smollergraph::Graph& graph) {
  // smollerGraph can't match a cycle by using one variable at both ends.
  // Combine each edge with a shortest path back, as in
  // https://algs4.cs.princeton.edu/42digraph/ShortestDirectedCycle.java.html.
  absl::StatusOr<smollergraph::Result> leads = smollergraph::Execute(
      graph,
      "MATCH p = shortestPath((r:Recipe)-[:MAKES|INTO*]->(i:Item)) "
      "RETURN r.name, i.name, p");
  if (!leads.ok()) return leads.status();
  std::map<std::pair<std::string, std::string>, std::string> ways;
  for (const std::vector<smollergraph::Cell>& row : leads->rows) {
    ways[{Text(row[0]), Text(row[1])}] = Text(row[2]);
  }
  absl::StatusOr<smollergraph::Result> inputs = smollergraph::Execute(
      graph, "MATCH (i:Item)-[:INTO]->(r:Recipe) RETURN i.name, r.name");
  if (!inputs.ok()) return inputs.status();
  std::vector<std::string> lines;
  for (const std::vector<smollergraph::Cell>& row : inputs->rows) {
    const std::string item = Text(row[0]);
    const auto back = ways.find({Text(row[1]), item});
    if (back != ways.end()) {
      lines.push_back(absl::StrCat(item, " leads back to ", item, ": (", item,
                                   ")-[:INTO]->", back->second));
    }
  }
  return lines;
}

}  // namespace nanommo
