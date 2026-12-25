#include "common/content/pack.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/content.h"
#include "common/content/pack.pb.h"
#include "common/content/seal.h"
#include "common/content/text.h"
#include "common/content/world.h"

namespace nanommo {

namespace {

template <typename Key, typename Entry>
void AddAll(const std::map<Key, Entry>& entries,
            google::protobuf::RepeatedPtrField<Entry>& into) {
  for (const auto& [key, entry] : entries) {
    *into.Add() = entry;
  }
}

template <typename Entry>
std::map<uint32_t, Entry> Indexed(
    const google::protobuf::RepeatedPtrField<Entry>& entries) {
  std::map<uint32_t, Entry> by_id;
  for (const Entry& entry : entries) {
    by_id.emplace(entry.id(), entry);
  }
  return by_id;
}

}  // namespace

absl::StatusOr<std::string> PackContent(const Content& content,
                                        const ContentKey& key) {
  pack::Pack pack;
  *pack.mutable_automatons() = content.automatons;
  *pack.mutable_campus() = content.campus;
  *pack.mutable_corruption() = content.corruption;
  AddAll(content.factions, *pack.mutable_factions()->mutable_factions());
  *pack.mutable_figures() = content.figures;
  *pack.mutable_fireworks() = content.fireworks;
  items::Items& items = *pack.mutable_items();
  AddAll(content.items.by_id, *items.mutable_items());
  items.mutable_starting()->Add(content.items.starting.begin(),
                                content.items.starting.end());
  monsters::Monsters& monsters = *pack.mutable_monsters();
  AddAll(content.monsters.kinds, *monsters.mutable_kinds());
  monsters.mutable_spawns()->Add(content.monsters.spawns.begin(),
                                 content.monsters.spawns.end());
  monsters.mutable_camps()->Add(content.monsters.camps.begin(),
                                content.monsters.camps.end());
  AddAll(content.monsters.bodies, *monsters.mutable_bodies());
  AddAll(content.monsters.rigs, *monsters.mutable_rigs());
  npcs::Npcs& npcs = *pack.mutable_npcs();
  AddAll(content.npcs.kinds, *npcs.mutable_kinds());
  npcs.mutable_spawns()->Add(content.npcs.spawns.begin(),
                             content.npcs.spawns.end());
  AddAll(content.quests, *pack.mutable_quests()->mutable_quests());
  AddAll(content.recipes, *pack.mutable_recipes()->mutable_recipes());
  *pack.mutable_rig() = content.rig;
  skills::Skills& skills = *pack.mutable_skills();
  AddAll(content.skills.by_id, *skills.mutable_skills());
  skills.mutable_starting()->Add(content.skills.starting.begin(),
                                 content.skills.starting.end());
  skills.set_attack(content.skills.attack);
  *skills.mutable_fishing() = content.skills.fishing;
  AddAll(content.skills.parts, *skills.mutable_parts());
  AddAll(content.skills.designs, *pack.mutable_designs());
  *pack.mutable_world() = content.world;
  AddAll(content.emotes, *pack.mutable_emotes()->mutable_emotes());
  std::string bytes;
  if (!pack.SerializeToString(&bytes)) {
    return absl::InternalError("the content wouldn't go into a pack");
  }
  return Seal(bytes, key);
}

absl::StatusOr<Content> ReadPack(const std::string& path,
                                 const ContentKey& key) {
  const absl::StatusOr<std::string> sealed = ReadFile(path);
  if (!sealed.ok()) {
    return sealed.status();
  }
  const absl::StatusOr<std::string> bytes = Unseal(*sealed, key);
  if (!bytes.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ", ", bytes.status().message()));
  }
  pack::Pack pack;
  if (!pack.ParseFromString(*bytes)) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, " isn't a pack of this client's content"));
  }
  std::map<std::string, rig::Rig> rigs;
  for (const rig::Rig& rig : pack.monsters().rigs()) {
    rigs.emplace(rig.name(), rig);
  }
  std::map<std::string, monsters::Body> bodies;
  for (const monsters::Body& body : pack.monsters().bodies()) {
    bodies.emplace(body.name(), body);
  }
  Content content{.automatons = pack.automatons(),
                  .campus = pack.campus(),
                  .corruption = pack.corruption(),
                  .emotes = Indexed(pack.emotes().emotes()),
                  .factions = Indexed(pack.factions().factions()),
                  .figures = pack.figures(),
                  .fireworks = pack.fireworks(),
                  .items = {.by_id = Indexed(pack.items().items()),
                            .starting = {pack.items().starting().begin(),
                                         pack.items().starting().end()}},
                  .monsters = {.kinds = Indexed(pack.monsters().kinds()),
                               .spawns = {pack.monsters().spawns().begin(),
                                          pack.monsters().spawns().end()},
                               .camps = {pack.monsters().camps().begin(),
                                         pack.monsters().camps().end()},
                               .bodies = std::move(bodies),
                               .rigs = std::move(rigs)},
                  .npcs = {.kinds = Indexed(pack.npcs().kinds()),
                           .spawns = {pack.npcs().spawns().begin(),
                                      pack.npcs().spawns().end()}},
                  .quests = Indexed(pack.quests().quests()),
                  .recipes = Indexed(pack.recipes().recipes()),
                  .rig = pack.rig(),
                  .skills = {.by_id = Indexed(pack.skills().skills()),
                             .starting = {pack.skills().starting().begin(),
                                          pack.skills().starting().end()},
                             .attack = pack.skills().attack(),
                             .parts = Indexed(pack.skills().parts()),
                             .designs = Indexed(pack.designs()),
                             .fishing = pack.skills().fishing()},
                  .world = pack.world()};
  UseWorld(content.world);
  return content;
}

}  // namespace nanommo
