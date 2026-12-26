#include "common/content/content.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "google/protobuf/io/coded_stream.h"
#include "google/protobuf/io/zero_copy_stream_impl_lite.h"

#include "common/content/buildings.h"
#include "common/content/rig.h"
#include "common/content/text.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

template <typename Table>
absl::Status Read(const std::string& folder, const char* file,
                  absl::StatusOr<Table> (*parse)(std::string_view),
                  Table& table) {
  const std::string path = absl::StrCat(folder, "/", file);
  const absl::StatusOr<std::string> text = ReadFile(path);
  if (!text.ok()) {
    return text.status();
  }
  absl::StatusOr<Table> parsed = parse(*text);
  if (!parsed.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ", ", parsed.status().message()));
  }
  table = *std::move(parsed);
  return absl::OkStatus();
}

// 64-bit FNV-1a. std::hash and absl::Hash can differ between machines.
constexpr uint64_t kOffsetBasis = 14695981039346656037u;
constexpr uint64_t kPrime = 1099511628211u;

void Add(uint64_t& hash, const google::protobuf::Message& message) {
  std::string bytes;
  {
    google::protobuf::io::StringOutputStream stream(&bytes);
    google::protobuf::io::CodedOutputStream coded(&stream);
    // Fixes the order of map entries. Equal messages then give equal bytes.
    coded.SetSerializationDeterministic(true);
    static_cast<void>(message.SerializeToCodedStream(&coded));
  }
  for (const char byte : bytes) {
    hash ^= static_cast<unsigned char>(byte);
    hash *= kPrime;
  }
}

bool HasEntryAt(const skills::Move& move, uint32_t ms) {
  return std::ranges::contains(move.keys(), ms, &skills::Key::at_ms) ||
         std::ranges::any_of(move.tracks(), [ms](const skills::Track& track) {
           return std::ranges::contains(track.places(), ms,
                                        &skills::Place::at_ms);
         });
}

absl::Status CheckCasts(const Content& content) {
  std::set<std::pair<uint32_t, std::string>> used;
  for (const auto& [id, kind] : content.monsters.kinds) {
    const auto swing = content.skills.by_id.find(kind.look().swing());
    if (swing == content.skills.by_id.end()) {
      continue;
    }
    for (const skills::Cast& cast : swing->second.look().casts()) {
      const auto skill =
          std::ranges::find(kind.skills(), cast.name(), &monsters::Skill::name);
      if (skill == kind.skills().end()) {
        continue;
      }
      used.emplace(swing->first, cast.name());
      if (!HasEntryAt(cast.move(), skill->telegraph_ms())) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", kind.name(), "'s ", cast.name(), " lands at ",
            skill->telegraph_ms(), " ms, where its move has no key"));
      }
    }
  }
  for (const auto& [id, skill] : content.skills.by_id) {
    for (const skills::Cast& cast : skill.look().casts()) {
      if (!used.contains({id, cast.name()})) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", skill.name(), " has a move for a ",
                         cast.name(), ", which its monsters don't have"));
      }
    }
  }
  return absl::OkStatus();
}

// The way between the stops depends on the seed. The server finds it on spawn.
absl::Status CheckRoutes(const Content& content) {
  for (const npcs::Spawn& spawn : content.npcs.spawns) {
    const std::string who =
        absl::StrCat("the ", content.npcs.kinds.at(spawn.kind()).name(), " in ",
                     spawn.land());
    if (spawn.has_route() && spawn.route().stops().empty()) {
      return absl::InvalidArgumentError(
          absl::StrCat(who, " has a route without stops"));
    }
    for (const npcs::Stop& stop : spawn.route().stops()) {
      const std::string where = absl::StrCat(stop.x(), ", ", stop.z());
      if (std::hypot(stop.x(), stop.z()) > kFarthestStop) {
        return absl::InvalidArgumentError(
            absl::StrCat(who, " has a stop at ", where, ", further than ",
                         kFarthestStop, " m from its place"));
      }
      if (spawn.way() != npcs::Spawn::NONE) {
        continue;
      }
      for (int land = 0; land < content.world.lands_size(); ++land) {
        if (content.world.lands(land).name() == spawn.land() &&
            NearABuilding(LandOf(content.world, land).town(),
                          spawn.x() + stop.x(), spawn.z() + stop.z(),
                          Terrain::kBuildingRoom + 0.2f)) {
          return absl::InvalidArgumentError(
              absl::StrCat(who, " has a stop at ", where, ", in a building"));
        }
      }
    }
  }
  return absl::OkStatus();
}

// Checks that the people a quest needs exist and stand in its land.
absl::Status CheckPeople(const Content& content, const quests::Quest& quest) {
  const auto stands = [&](uint32_t kind) {
    return std::ranges::any_of(
        content.npcs.spawns, [&](const npcs::Spawn& spawn) {
          return spawn.kind() == kind && TakesPlaceIn(quest, spawn.land());
        });
  };
  for (const quests::Meet& meet : quest.meet()) {
    const auto kind = content.npcs.kinds.find(meet.npc());
    if (kind == content.npcs.kinds.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", quest.name(), " asks to meet an NPC ",
                       meet.npc(), " that isn't in the NPCs file"));
    }
    if (!stands(meet.npc())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", quest.name(), " asks to meet the ",
                       kind->second.name(), ", who doesn't stand in ",
                       quest.land().empty() ? "a land" : quest.land()));
    }
  }
  for (const quests::Meet& meet : quest.meet()) {
    if (std::ranges::none_of(content.npcs.spawns,
                             [&](const npcs::Spawn& spawn) {
                               return spawn.kind() == meet.npc() &&
                                      TakesPlaceIn(quest, spawn.land()) &&
                                      !spawn.where().empty();
                             })) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", quest.name(), " asks to meet the ",
                       content.npcs.kinds.at(meet.npc()).name(),
                       ", whose spawn has no where"));
    }
  }
  if (!quest.land().empty() && !stands(quest.giver())) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", quest.name(), " has a giver, the ",
                     content.npcs.kinds.at(quest.giver()).name(),
                     ", who doesn't stand in ", quest.land()));
  }
  return absl::OkStatus();
}

absl::Status CheckLandNames(const Content& content) {
  std::set<std::string> lands;
  for (const world::Land& land : content.world.lands()) {
    lands.insert(land.name());
  }
  std::vector<std::string_view> standing;
  standing.reserve(content.monsters.spawns.size() +
                   content.monsters.camps.size() + content.npcs.spawns.size());
  for (const monsters::Spawn& spawn : content.monsters.spawns) {
    standing.push_back(spawn.land());
  }
  for (const monsters::Camps& camps : content.monsters.camps) {
    standing.push_back(camps.land());
  }
  for (const npcs::Spawn& spawn : content.npcs.spawns) {
    standing.push_back(spawn.land());
  }
  for (const corruption::Ground& ground : content.corruption.grounds()) {
    standing.insert(standing.end(), ground.lands().begin(),
                    ground.lands().end());
  }
  for (const std::string_view land : standing) {
    if (!lands.contains(std::string(land))) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no land called ", land));
    }
  }
  return absl::OkStatus();
}

// The rig that a body names, or the players'.
const rig::Rig& RigOf(const Content& content, const monsters::Body& body) {
  const auto named = content.monsters.rigs.find(body.rig());
  return named != content.monsters.rigs.end() ? named->second : content.rig;
}

absl::Status CheckBodies(const Content& content) {
  for (const auto& [name, body] : content.monsters.bodies) {
    const rig::Rig& rig = RigOf(content, body);
    if (absl::Status checked = CheckPieces(body, rig); !checked.ok()) {
      return checked;
    }
    if (const absl::Status checked = CheckIdles(body.idles(), rig);
        !checked.ok()) {
      return absl::InvalidArgumentError(
          absl::StrCat("in the body \"", name, "\", ", checked.message()));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckMachines(const Content& content) {
  for (const automatons::Automaton& automaton :
       content.automatons.automatons()) {
    const auto body = content.monsters.bodies.find(automaton.body());
    if (!automaton.body().empty() && (body == content.monsters.bodies.end() ||
                                      !body->second.rig().empty())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the automaton \"", automaton.name(), "\" has a body \"",
          automaton.body(),
          "\" that isn't in the monsters file on the players' rig"));
    }
  }
  return CheckAutomatons(content.automatons, content.rig, content.world);
}

// Idles for NPCs are in the players' rig, and a body's idles are for all.
absl::Status CheckIdleNpcs(const Content& content) {
  for (const rig::Idle& idle : content.rig.idles()) {
    for (const uint32_t npc : idle.npcs()) {
      if (!content.npcs.kinds.contains(npc)) {
        return absl::InvalidArgumentError(
            absl::StrCat("the idle \"", idle.name(), "\" is for an NPC ", npc,
                         " that isn't in the NPCs file"));
      }
    }
  }
  for (const auto& [name, body] : content.monsters.bodies) {
    const auto own = content.monsters.rigs.find(body.rig());
    for (const auto* idles : {&body.idles(), own != content.monsters.rigs.end()
                                                 ? &own->second.idles()
                                                 : &body.idles()}) {
      for (const rig::Idle& idle : *idles) {
        if (!idle.npcs().empty()) {
          return absl::InvalidArgumentError(
              absl::StrCat("in the body \"", name, "\", the idle \"",
                           idle.name(), "\" is for NPCs"));
        }
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckStandingRoom(const Content& content) {
  // The position at a gate depends on the seed. The server checks it on spawn.
  for (const npcs::Spawn& spawn : content.npcs.spawns) {
    if (spawn.way() != npcs::Spawn::NONE) {
      continue;
    }
    for (int land = 0; land < content.world.lands_size(); ++land) {
      if (content.world.lands(land).name() == spawn.land() &&
          NearABuilding(LandOf(content.world, land).town(), spawn.x(),
                        spawn.z(), Terrain::kBuildingRoom + 0.2f)) {
        return absl::InvalidArgumentError(absl::StrCat(
            "an NPC of kind ", spawn.kind(), " stands in a building in ",
            spawn.land(), ", at ", spawn.x(), ", ", spawn.z()));
      }
    }
  }
  return absl::OkStatus();
}

// The joints that a figure's parts are on have to be in its rig.
absl::Status CheckJoints(
    const std::set<std::string>& joints,
    const google::protobuf::RepeatedPtrField<figures::Part>& parts,
    std::string_view whose) {
  for (const figures::Part& part : Unfold(parts)) {
    std::vector<std::string> used = {part.bone(), part.from(), part.to()};
    for (const figures::Ring& ring : part.shell().rings()) {
      used.push_back(ring.bone());
      used.push_back(ring.with());
    }
    for (const figures::Plumes::Root& root : part.plumes().roots()) {
      used.push_back(root.bone());
    }
    for (const std::string& joint : used) {
      if (!joint.empty() && !joints.contains(joint)) {
        return absl::InvalidArgumentError(absl::StrCat(
            whose, " has a part on a joint ", joint, " that isn't in the rig"));
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckParts(const Content& content) {
  const std::set<std::string> joints = JointNames(content.rig);
  absl::Status rigged = CheckJoints(joints, content.figures.body(), "the body");
  for (int i = 0; rigged.ok() && i < content.figures.hairs_size(); ++i) {
    rigged = CheckJoints(joints, content.figures.hairs(i).parts(),
                         "a way to wear hair");
  }
  for (const auto& [id, item] : content.items.by_id) {
    if (rigged.ok()) {
      rigged = CheckJoints(joints, item.look().parts(),
                           absl::StrCat("the ", item.name()));
    }
    if (rigged.ok()) {
      rigged = CheckJoints(joints, item.look().hood(),
                           absl::StrCat("the hood of the ", item.name()));
    }
  }
  for (const auto& [name, body] : content.monsters.bodies) {
    if (rigged.ok()) {
      rigged = CheckJoints(JointNames(RigOf(content, body)), body.parts(),
                           absl::StrCat("the body ", name));
    }
  }
  return rigged;
}

// The moves of a monster's swing have to fit the rig of its body.
absl::Status CheckSwing(const monsters::Kind& kind, const skills::Skill& swing,
                        const rig::Rig& rig) {
  const std::set<std::string> bones = JointNames(rig);
  std::vector<const skills::Move*> moves = {&swing.look().move()};
  for (const skills::Move& variant : swing.look().variants()) {
    moves.push_back(&variant);
  }
  for (const skills::Cast& cast : swing.look().casts()) {
    moves.push_back(&cast.move());
  }
  for (const skills::Move* move : moves) {
    for (const std::string& bone : BonesOf(*move)) {
      if (!bones.contains(bone)) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", kind.name(), " swings with the ", swing.name(),
            ", which turns a bone ", bone, " its rig doesn't have"));
      }
    }
    if (const absl::Status checked = CheckMove(*move, "move", rig);
        !checked.ok()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " swings with the ", swing.name(),
                       ", where ", checked.message()));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckMonsterKinds(const Content& content) {
  for (const auto& [id, kind] : content.monsters.kinds) {
    for (const monsters::Drop& drop : kind.loot()) {
      if (!content.items.by_id.contains(drop.item())) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " drops an item ", drop.item(),
                         " that isn't in the items file"));
      }
    }
    const monsters::Look& look = kind.look();
    if (look.holds() != 0 && !content.items.by_id.contains(look.holds())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " holds an item ", look.holds(),
                       " that isn't in the items file"));
    }
    if (look.swing() != 0 && !content.skills.by_id.contains(look.swing())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " swings with a skill ",
                       look.swing(), " that isn't in the skills file"));
    }
    const auto body = content.monsters.bodies.find(look.body());
    if (look.swing() != 0 && body != content.monsters.bodies.end()) {
      if (absl::Status checked =
              CheckSwing(kind, content.skills.by_id.at(look.swing()),
                         RigOf(content, body->second));
          !checked.ok()) {
        return checked;
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckNpcKinds(const Content& content) {
  for (const auto& [id, kind] : content.npcs.kinds) {
    const npcs::Look& look = kind.look();
    if (!look.body().empty() &&
        !content.monsters.bodies.contains(look.body())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has a body \"", look.body(),
                       "\" that isn't in the monsters file"));
    }
    if (std::cmp_greater_equal(look.hair(), content.figures.hairs_size())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has a hair ", look.hair(),
                       " that isn't in the figures file"));
    }
    std::vector<uint32_t> worn(look.wearing().begin(), look.wearing().end());
    if (look.weapon() != 0) {
      worn.push_back(look.weapon());
    }
    for (const uint32_t item : worn) {
      if (!content.items.by_id.contains(item)) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " wears an item ", item,
                         " that isn't in the items file"));
      }
    }
    for (const uint32_t skill : kind.teaches()) {
      if (!content.skills.by_id.contains(skill)) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " teaches a skill ", skill,
                         " that isn't in the skills file"));
      }
    }
    for (const npcs::Ware& ware : kind.sells()) {
      if (!content.items.by_id.contains(ware.item())) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " sells an item ", ware.item(),
                         " that isn't in the items file"));
      }
      if (ware.price() == 0) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", kind.name(), " sells the ",
                         content.items.by_id.at(ware.item()).name(),
                         " for nothing, where it needs a price"));
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckPets(const Content& content) {
  for (const auto& [id, item] : content.items.by_id) {
    const bool pet = item.equip().slot() == items::SLOT_PET;
    if (pet != item.look().has_pet()) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", item.name(),
          pet ? " goes in the pet slot, but its look has no pet"
              : " has a pet in its look, but doesn't go in the pet slot"));
    }
    if (!pet) {
      continue;
    }
    if (!content.monsters.bodies.contains(item.look().pet().body())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", item.name(), " has a body ", item.look().pet().body(),
          " that isn't in the monsters file"));
    }
    if (item.look().pet().height() <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", item.name(), " is a pet with no height"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckQuests(const Content& content) {
  for (const auto& [id, quest] : content.quests) {
    if (!content.npcs.kinds.contains(quest.giver())) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", quest.name(), " has a giver ", quest.giver(),
                       " that isn't in the NPCs file"));
    }
    if (quest.meet().empty() &&
        !content.monsters.kinds.contains(quest.kill().monster())) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", quest.name(), " asks for a monster ", quest.kill().monster(),
          " that isn't in the monsters file"));
    }
    if (const absl::Status people = CheckPeople(content, quest); !people.ok()) {
      return people;
    }
    for (const quests::Prize& prize : quest.prizes()) {
      if (!content.items.by_id.contains(prize.item())) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", quest.name(), " gives an item ", prize.item(),
                         " that isn't in the items file"));
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckRecipes(const Content& content) {
  // The output of a recipe has to fit in one empty bag slot.
  const auto in_a_slot = [&content](const recipes::Recipe& recipe,
                                    std::string_view verb,
                                    const recipes::ItemCount& some) {
    const auto item = content.items.by_id.find(some.item());
    if (item == content.items.by_id.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat(recipe.name(), " ", verb, " an item ", some.item(),
                       " that isn't in the items file"));
    }
    if (some.count() > StackSize(item->second)) {
      return absl::InvalidArgumentError(
          absl::StrCat(recipe.name(), " ", verb, " ", some.count(), " of the ",
                       item->second.name(), ", which don't fit in a slot"));
    }
    return absl::OkStatus();
  };
  for (const auto& [id, recipe] : content.recipes) {
    absl::Status fits;
    for (int i = 0; fits.ok() && i < recipe.inputs_size(); ++i) {
      fits = in_a_slot(recipe, "takes", recipe.inputs(i));
    }
    if (fits.ok()) {
      fits = in_a_slot(recipe, "makes", recipe.output());
    }
    if (!fits.ok()) {
      return fits;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckCatches(const Content& content) {
  for (const world::Biome& biome : content.world.biomes()) {
    for (const world::Catch& caught : biome.catches()) {
      if (!content.items.by_id.contains(caught.item())) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", biome.name(), " biome catches an item ",
                         caught.item(), " that isn't in the items file"));
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckFactions(const Content& content) {
  for (const auto& [id, faction] : content.factions) {
    if (!content.npcs.kinds.contains(faction.herald())) {
      return absl::InvalidArgumentError(
          absl::StrCat(faction.name(), " has a herald ", faction.herald(),
                       " that isn't in the NPCs file"));
    }
    if (!BaseOf(content.campus, id)) {
      return absl::InvalidArgumentError(
          absl::StrCat(faction.name(), " has no base in Campus Martius"));
    }
  }
  return absl::OkStatus();
}

// Radius of Campus Martius's clearing, which has no trees.
float FieldOf(const Content& content) {
  return ShapeOf(content.world, BattleLandOf(content.world)).clearing;
}

absl::Status CheckBases(const Content& content) {
  const float field = FieldOf(content);
  for (const campus::Base& base : content.campus.bases()) {
    if (!content.factions.contains(base.faction())) {
      return absl::InvalidArgumentError(
          absl::StrCat("Campus Martius has a base for a faction ",
                       base.faction(), " that isn't in the factions file"));
    }
    if (std::hypot(base.x(), base.z()) >= field) {
      return absl::InvalidArgumentError(
          absl::StrCat(content.factions.at(base.faction()).name(),
                       "'s base in Campus Martius is past its field"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckStandards(const Content& content) {
  const float field = FieldOf(content);
  // Adds would spawn as open-world monsters, which a battlefield can't have.
  for (const campus::Point& point : content.campus.points()) {
    if (std::hypot(point.x(), point.z()) >= field) {
      return absl::InvalidArgumentError(absl::StrCat(
          "Campus Martius's ", point.name(), " is past its field"));
    }
    for (const auto& [role, id] : {std::pair{"warden", point.warden()},
                                   std::pair{"guardian", point.guardian()}}) {
      const auto boss = content.monsters.kinds.find(id);
      if (boss == content.monsters.kinds.end()) {
        return absl::InvalidArgumentError(
            absl::StrCat("Campus Martius's ", point.name(), " has a ", role,
                         " ", id, " that isn't in the monsters file"));
      }
      if (boss->second.phases().empty()) {
        return absl::InvalidArgumentError(
            absl::StrCat("Campus Martius's ", point.name(), " has a ", role,
                         ", the ", boss->second.name(), ", that isn't a boss"));
      }
      for (const monsters::Phase& phase : boss->second.phases()) {
        if (!phase.adds().empty()) {
          return absl::InvalidArgumentError(absl::StrCat(
              "Campus Martius's ", point.name(), " has a ", role, ", the ",
              boss->second.name(), ", that calls up adds"));
        }
      }
    }
  }
  return absl::OkStatus();
}

absl::Status CheckTowers(const Content& content) {
  const float field = FieldOf(content);
  for (const campus::Tower& tower : content.campus.towers()) {
    const auto faction = content.factions.find(tower.faction());
    if (faction == content.factions.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat("Campus Martius has a tower for a faction ",
                       tower.faction(), " that isn't in the factions file"));
    }
    const std::string where = absl::StrCat(
        faction->second.name(), "'s tower at ", tower.x(), ", ", tower.z());
    if (std::hypot(tower.x(), tower.z()) >= field) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " is past Campus Martius's field"));
    }
    const auto kind = content.monsters.kinds.find(tower.kind());
    if (kind == content.monsters.kinds.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " is a kind ", tower.kind(),
                       " that isn't in the monsters file"));
    }
    if (!kind->second.look().tower()) {
      return absl::InvalidArgumentError(absl::StrCat(
          where, " is a ", kind->second.name(), ", which isn't a tower"));
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<Content> ReadContent(const std::string& folder) {
  Content content;
  absl::Status read =
      Read(folder, "automatons.txtpb", ParseAutomatons, content.automatons);
  if (read.ok()) {
    read = Read(folder, "campus.txtpb", ParseCampus, content.campus);
  }
  if (read.ok()) {
    read =
        Read(folder, "corruption.txtpb", ParseCorruption, content.corruption);
  }
  if (read.ok()) {
    read = Read(folder, "emotes.txtpb", ParseEmotes, content.emotes);
  }
  if (read.ok()) {
    read = Read(folder, "factions.txtpb", ParseFactions, content.factions);
  }
  if (read.ok()) {
    read = Read(folder, "figures.txtpb", ParseFigures, content.figures);
  }
  if (read.ok()) {
    read = Read(folder, "fireworks.txtpb", ParseFireworks, content.fireworks);
  }
  if (read.ok()) {
    read = Read(folder, "items.txtpb", ParseItems, content.items);
  }
  if (read.ok()) {
    read = Read(folder, "monsters.txtpb", ParseMonsters, content.monsters);
  }
  if (read.ok()) {
    read = Read(folder, "npcs.txtpb", ParseNpcs, content.npcs);
  }
  if (read.ok()) {
    read = Read(folder, "quests.txtpb", ParseQuests, content.quests);
  }
  if (read.ok()) {
    read = Read(folder, "recipes.txtpb", ParseRecipes, content.recipes);
  }
  if (read.ok()) {
    read = Read(folder, "rig.txtpb", ParseRig, content.rig);
  }
  if (read.ok()) {
    read = Read(folder, "skills.txtpb", ParseSkills, content.skills);
  }
  if (read.ok()) {
    read = Read(folder, "world.txtpb", ParseWorld, content.world);
  }
  if (!read.ok()) {
    return read;
  }
  const absl::Status checked = CheckContent(content);
  if (!checked.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(folder, ", ", checked.message()));
  }
  UseWorld(content.world);
  return content;
}

absl::Status CheckContent(const Content& content) {
  for (absl::Status (*const check)(const Content&) :
       {CheckLandNames, CheckBodies, CheckMachines, CheckIdleNpcs, CheckRoutes,
        CheckStandingRoom, CheckParts, CheckCasts, CheckMonsterKinds,
        CheckNpcKinds, CheckPets, CheckQuests, CheckRecipes, CheckCatches,
        CheckFactions, CheckBases, CheckStandards, CheckTowers}) {
    if (absl::Status checked = check(content); !checked.ok()) {
      return checked;
    }
  }
  return absl::OkStatus();
}

uint64_t ClientHash(const Content& content) {
  uint64_t hash = kOffsetBasis;
  // Clear the presets, which don't affect the simulation.
  figures::Figures figures = content.figures;
  figures.clear_presets();
  Add(hash, figures);
  // Clear the idles, which don't affect the simulation.
  const auto add_rig = [&hash](rig::Rig rig) {
    rig.clear_idle();
    rig.clear_idles();
    Add(hash, rig);
  };
  add_rig(content.rig);
  // Clear the fields the client doesn't read.
  for (const auto& [id, item] : content.items.by_id) {
    items::Item seen = item;
    seen.clear_weapon();
    Add(hash, seen);
  }
  // Clear the pieces, the material and the idles, which don't affect the
  // simulation.
  for (const auto& [name, body] : content.monsters.bodies) {
    monsters::Body seen = body;
    seen.clear_pieces();
    seen.clear_falls_apart();
    seen.clear_material();
    seen.clear_idles();
    Add(hash, seen);
  }
  for (const auto& [name, rig] : content.monsters.rigs) {
    add_rig(rig);
  }
  for (const auto& [id, kind] : content.monsters.kinds) {
    monsters::Kind seen;
    seen.set_id(id);
    seen.set_name(kind.name());
    *seen.mutable_look() = kind.look();
    seen.mutable_look()->clear_material();
    for (monsters::Skill skill : kind.skills()) {
      skill.clear_damage();
      skill.clear_cooldown_ms();
      skill.clear_range();
      *seen.add_skills() = std::move(skill);
    }
    for (const monsters::Phase& phase : kind.phases()) {
      seen.add_phases()->set_health(phase.health());
    }
    Add(hash, seen);
  }
  for (const auto& [id, kind] : content.npcs.kinds) {
    npcs::Kind seen;
    seen.set_id(id);
    seen.set_name(kind.name());
    seen.set_talks(kind.talks());
    *seen.mutable_look() = kind.look();
    *seen.mutable_teaches() = kind.teaches();
    *seen.mutable_sells() = kind.sells();
    *seen.mutable_lines() = kind.lines();
    Add(hash, seen);
  }
  for (const auto& [id, quest] : content.quests) {
    Add(hash, quest);
  }
  for (const auto& [id, recipe] : content.recipes) {
    Add(hash, recipe);
  }
  for (const auto& [id, faction] : content.factions) {
    Add(hash, faction);
  }
  Add(hash, content.campus);
  for (const auto& [id, skill] : content.skills.by_id) {
    skills::Skill seen = skill;
    seen.clear_effect();
    seen.mutable_look()->clear_element();
    seen.mutable_look()->clear_art();
    seen.mutable_look()->clear_move();
    seen.mutable_look()->clear_variants();
    seen.mutable_look()->clear_casts();
    Add(hash, seen);
  }
  for (const auto& [id, part] : content.skills.parts) {
    skills::Part seen = part;
    seen.clear_effect();
    if (seen.has_look()) {
      seen.mutable_look()->clear_art();
    }
    Add(hash, seen);
  }
  Add(hash, content.skills.fishing);
  for (const auto& [id, emote] : content.emotes) {
    Add(hash, emote);
  }
  // Clear visual fields that don't affect the terrain.
  world::World seen = content.world;
  for (world::Biome& biome : *seen.mutable_biomes()) {
    biome.clear_catches();
    biome.clear_day();
    biome.clear_dawn();
    biome.clear_dusk();
    biome.clear_night();
    biome.clear_aurora();
    biome.clear_glow();
    biome.clear_grade();
    biome.clear_night_grade();
    biome.clear_motes();
    biome.clear_magic();
    biome.clear_discs();
    biome.clear_turf();
    biome.clear_plants();
    biome.clear_floor();
    biome.clear_flyers();
    biome.clear_winter();
    if (biome.has_sea()) {
      biome.mutable_sea()->clear_crust();
    }
  }
  if (seen.has_defaults()) {
    seen.mutable_defaults()->clear_pastures();
    seen.mutable_defaults()->clear_roads();
    seen.mutable_defaults()->clear_landmarks();
  }
  for (world::Land& land : *seen.mutable_lands()) {
    land.clear_pastures();
    if (land.has_town()) {
      land.mutable_town()->clear_name();
    }
    land.clear_roads();
    land.clear_landmarks();
    if (land.has_castle()) {
      land.mutable_castle()->clear_look();
    }
  }
  if (seen.has_continent()) {
    for (world::Continent::Neck& neck :
         *seen.mutable_continent()->mutable_necks()) {
      for (world::Road* road : {neck.mutable_north(), neck.mutable_south()}) {
        road->clear_earth();
        road->clear_lanterns();
      }
    }
  }
  Add(hash, seen);
  return hash;
}

}  // namespace nanommo
