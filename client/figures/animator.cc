#include "client/figures/animator.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/strides.h"
#include "client/i18n/names.h"
#include "common/content/quests.h"
#include "common/content/skills.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/world/walking.h"

namespace nanommo {

namespace {

// In meters, how near a pet comes, sets off and is put back.
constexpr float kPetNear = 1.1f;
constexpr float kPetSetOff = 2.1f;
constexpr float kPetReach = 15.0f;
// m/s, and m/s more per meter that it is behind.
constexpr float kPetSlowest = 0.6f;
constexpr float kPetFastest = 10.0f;
constexpr float kPetCatchesUp = 1.5f;
// m/s over which it gallops, and under which it trots again.
constexpr float kPetGallops = 3.4f;
constexpr float kPetTrots = 2.8f;
// m/s^2.
constexpr float kPetSpeedsUp = 13.0f;
constexpr float kPetBrakes = 40.0f;

// The place under the hand of an owner who pets it.
constexpr float kPetTooNear = 0.12f;
// Cosine of the angle to the owner.
constexpr float kPetFaces = 0.95f;
// Radians a second.
constexpr float kTurnsToPet = 7.0f;

// Meters above the swimming depth over which the swimming pose blends in.
constexpr float kFloating = 0.15f;

// Per second, how fast `climb` follows.
constexpr float kClimbRate = 6.0f;

// Meters above the ground or a top, below which the soles are on it.
constexpr float kClear = 0.03f;

// Of Leap::climb. Per second, and m/s.
constexpr float kLeapRate = 30.0f;
constexpr float kFastest = 8.0f;

// Radians per m/s of the climb, and per second.
constexpr float kTilts = 0.055f;
constexpr float kTiltRate = 10.0f;

// Of a dash. m/s of the drawn figure at the start, which mounts stay below, and
// Rush::due and the time with a fast turn in seconds.
constexpr float kSetsOff = 12.0f;
constexpr float kDue = 0.35f;
constexpr float kTurnsFor = 0.25f;
// Radians per second.
constexpr float kDashTurn = 14.0f * std::numbers::pi_v<float>;

// Meters per second, at which a vertical stroke is at full speed.
constexpr float kFullClimb = 1.0f;

// Cycles per second of the rig's moves.
constexpr float kTreads = 0.45f;
constexpr float kSwims = 0.5f;
constexpr float kCrawls = 0.8f;
constexpr float kDives = 0.75f;

constexpr float kTreadPitch = 8.0f * DEG2RAD;
constexpr float kSurfacePitch = 76.0f * DEG2RAD;
constexpr float kCrawlPitch = 83.0f * DEG2RAD;
constexpr float kDivePitch = 155.0f * DEG2RAD;

// Meters that a swimmer at the surface rides higher, and the depth of a dive
// that ends this and the pitch above.
constexpr float kRides = 0.12f;
constexpr float kCrawlRides = 0.17f;
constexpr float kSunken = 0.4f;
// Meters that a swimmer in place hangs lower, with the shoulders at the
// surface.
constexpr float kHangs = 0.25f;

template <typename Shown>
bool Afflicted(const Shown& shown, protocol::Affliction affliction) {
  return std::ranges::find(shown.afflictions(), affliction) !=
         shown.afflictions().end();
}

float Turn(float from, float to, float step) {
  const float gap = std::remainder(to - from, 2.0f * std::numbers::pi_v<float>);
  return from + std::clamp(gap, -step, step);
}

bool Fishing(const skills::Fishing& fishing, uint32_t skill) {
  return skill != 0 && (skill == fishing.cast() || skill == fishing.wait() ||
                        skill == fishing.bite() || skill == fishing.reel());
}

bool IsTool(const ItemTable& items, uint32_t id) {
  const auto item = items.by_id.find(id);
  return item != items.by_id.end() && item->second.has_tool();
}

// Which hands hold their items in a skill.
enum class InHand { kBoth, kMain, kNone };

// Fishing takes the rod in the main hand alone, as a harvest takes the tool.
InHand InHandOf(const Content& content, const Figure& figure) {
  if (figure.fishing || Fishing(content.skills.fishing, figure.to_skill)) {
    return InHand::kMain;
  }
  const auto resource =
      std::ranges::find_if(content.resources, [&figure](const auto& entry) {
        return figure.to_skill != 0 && entry.second.pose() == figure.to_skill;
      });
  if (resource == content.resources.end()) {
    return InHand::kBoth;
  }
  return resource->second.tool().empty() ? InHand::kNone : InHand::kMain;
}

void Handle(Figure& figure, bool hurt, InHand hands, float seconds) {
  if (figure.to == protocol::MOTION_DEAD) {
    return;
  }
  if (figure.swim != Swim::kNone) {
    for (Stow& stow : figure.stows) {
      stow.rest = Stow::kRest;
      stow.Update(false, false, seconds);
    }
    return;
  }
  if (figure.pets) {
    figure.stows[0].rest = figure.stows[1].rest = Stow::kRest;
  }
  if (hands == InHand::kNone) {
    for (Stow& stow : figure.stows) {
      stow.rest = Stow::kRest;
    }
  }
  const bool fights =
      hands == InHand::kBoth && (figure.to == protocol::MOTION_ATTACK ||
                                 figure.to == protocol::MOTION_SKILL);
  figure.stows[0].Update(fights || hands == InHand::kMain, hurt, seconds);
  figure.stows[1].Update(fights, hurt, seconds);
}

template <typename Unit>
Figure Follow(const std::map<uint32_t, Figure>& figures, const Unit& unit,
              uint32_t skill, uint32_t casts, float seconds) {
  const Vector3 target{unit.drawn_x(), 0.0f, unit.drawn_z()};
  const auto found = figures.find(unit.id());
  const bool back = found != figures.end() &&
                    found->second.to == protocol::MOTION_DEAD &&
                    unit.motion() != protocol::MOTION_DEAD;
  Figure figure = found != figures.end() && !back
                      ? found->second
                      : Figure{.position = target,
                               .yaw = unit.yaw(),
                               .from = unit.motion(),
                               .from_skill = skill,
                               .to = unit.motion(),
                               .to_skill = skill};
  if (back) {
    figure.rise = 0.0f;
  }
  if constexpr (std::is_same_v<Unit, protocol::Player>) {
    if (found == figures.end() || back) {
      figure.stows.fill(kStowed);
    }
  }
  figure.rise = std::min(figure.rise + seconds / Animator::kRise, 1.0f);
  figure.id = unit.id();
  figure.storey = unit.storey();
  figure.level = static_cast<int>(unit.level());
  figure.health = static_cast<int>(unit.health());
  figure.max_health = static_cast<int>(unit.max_health());

  figure.from_time += seconds;
  figure.to_time += seconds;
  if (unit.motion() != figure.to || skill != figure.to_skill ||
      casts != figure.casts) {
    figure.from = figure.to;
    figure.from_skill = figure.to_skill;
    figure.from_time = figure.to_time;
    figure.to = unit.motion();
    figure.to_skill = skill;
    figure.to_time = 0.0f;
    figure.blend = 0.0f;
  }
  figure.casts = casts;
  const bool recovers = std::is_same_v<Unit, protocol::Monster> &&
                        figure.from == protocol::MOTION_SKILL &&
                        figure.to != protocol::MOTION_DEAD;
  figure.blend =
      std::min(figure.blend + seconds / (recovers ? Animator::kRecoverTime
                                                  : Animator::kBlendTime),
               1.0f);

  // The interpolation has smoothed it already.
  figure.position = target;
  const float follow = 1.0f - std::exp(-Animator::kFollowRate * seconds);
  if constexpr (std::is_same_v<Unit, protocol::Monster>) {
    figure.lift = Lerp(figure.lift, unit.height(), follow);
  }
  figure.yaw = Turn(figure.yaw, unit.yaw(), Animator::kTurnRate * seconds);
  return figure;
}

const monsters::Skill* SkillOf(const monsters::Kind& kind, uint32_t id) {
  const auto skill = std::ranges::find(kind.skills(), id, &monsters::Skill::id);
  return skill != kind.skills().end() ? &*skill : nullptr;
}

uint32_t CastOf(const Content& content, const monsters::Kind& kind,
                uint32_t skill) {
  const monsters::Skill* used = SkillOf(kind, skill);
  const auto swing = content.skills.by_id.find(kind.look().swing());
  if (used == nullptr || swing == content.skills.by_id.end()) {
    return 0;
  }
  const auto& casts = swing->second.look().casts();
  const auto cast = std::ranges::find(casts, used->name(), &skills::Cast::name);
  return cast != casts.end() ? static_cast<uint32_t>(cast - casts.begin()) + 1
                             : 0;
}

// The server sends whom a monster faces as a yaw alone. That is the player
// closest to the line ahead of it.
uint32_t PreyOf(const Figure& monster,
                const std::map<uint32_t, Figure>& players, float reach) {
  // Meters.
  constexpr float kAside = 1.2f;
  constexpr float kBeyond = 1.5f;
  uint32_t prey = 0;
  float nearest = kAside;
  for (const auto& [id, player] : players) {
    const float x = player.position.x - monster.position.x;
    const float z = player.position.z - monster.position.z;
    const float ahead = x * std::sin(monster.yaw) + z * std::cos(monster.yaw);
    const float aside =
        std::abs(x * std::cos(monster.yaw) - z * std::sin(monster.yaw));
    if (player.to != protocol::MOTION_DEAD && player.storey == monster.storey &&
        ahead > 0.0f && ahead < reach + kBeyond && aside < nearest) {
      nearest = aside;
      prey = id;
    }
  }
  return prey;
}

void Aim(Figure& monster, const std::map<uint32_t, Figure>& players,
         const monsters::Kind& kind, const protocol::Monster& sent,
         float seconds) {
  const monsters::Skill* cast = SkillOf(kind, sent.skill());
  const bool casts = monster.to == protocol::MOTION_SKILL && cast != nullptr;
  const bool recovers =
      monster.from == protocol::MOTION_SKILL && monster.blend < 1.0f;
  if ((!casts && monster.to != protocol::MOTION_ATTACK) ||
      (recovers && !casts)) {
    return;
  }
  const float swing = casts ? 0.0f : monster.swing;
  const float into =
      swing > 0.0f ? std::fmod(monster.to_time, swing) : monster.to_time;
  if (into <= seconds || monster.to_time <= 0.0f) {
    monster.prey =
        PreyOf(monster, players, casts ? cast->range() : kind.fight().reach());
    monster.aim.reset();
  }
  const float hit =
      casts ? static_cast<float>(cast->telegraph_ms()) / 1000.0f : monster.hit;
  if (sent.target() != 0 && into < hit) {
    monster.prey = sent.target();
  }
  const auto prey = players.find(monster.prey);
  if (prey != players.end() && prey->second.to != protocol::MOTION_DEAD &&
      (into < hit || !monster.aim)) {
    monster.aim = prey->second.position;
  }
}

Color ColorOf(const std::map<uint32_t, factions::Faction>& factions,
              uint32_t faction) {
  const auto found = factions.find(faction);
  return found != factions.end() ? GetColor(found->second.color()) : BLANK;
}

// Walks, or steps on the spot in a turn.
void Stride(Figure& figure, const protocol::Npc& npc, float seconds) {
  // Radians left of a turn that takes steps, and how far they reach.
  constexpr float kSteps = 0.35f;
  constexpr float kShort = 0.5f;
  const auto left = [&] {
    return std::remainder(npc.yaw() - figure.yaw,
                          2.0f * std::numbers::pi_v<float>);
  };
  const bool walks = npc.arrives_in() > 0;
  const bool turns = !walks && std::abs(left()) > kSteps;
  const float pace =
      walks
          ? 1000.0f * std::hypot(Metres(npc.to_x_cm()), Metres(npc.to_z_cm())) /
                static_cast<float>(npc.arrives_in())
          : kWalkSpeed;
  const protocol::Motion motion =
      walks || turns ? protocol::MOTION_WALK : protocol::MOTION_IDLE;
  if (motion != figure.to) {
    figure.from = figure.to;
    figure.from_time = figure.to_time;
    figure.to = motion;
    figure.to_time = 0.0f;
    figure.blend = 1.0f - figure.blend;
    figure.stopped = true;
  }
  const auto passes = [&](protocol::Motion moves) {
    return moves == protocol::MOTION_WALK ? seconds * pace / kWalkSpeed
                                          : seconds;
  };
  figure.from_time += passes(figure.from);
  figure.to_time += passes(figure.to);
  const float most = turns ? kShort : 1.0f;
  const float step = seconds / Animator::kBlendTime;
  figure.blend = figure.blend > most ? std::max(figure.blend - step, most)
                                     : std::min(figure.blend + step, most);
  figure.yaw = Turn(figure.yaw, npc.yaw(), Animator::kNpcTurnRate * seconds);
  const float follow = 1.0f - std::exp(-Animator::kFollowRate * seconds);
  figure.glance =
      Lerp(figure.glance,
           std::clamp(left(), -Animator::kGlance, Animator::kGlance), follow);
  const float heeds = seconds / Animator::kHeeds;
  figure.heed =
      std::clamp(figure.heed + (npc.heeds() != 0 ? heeds : -heeds), 0.0f, 1.0f);
}

// What a figure does with the hands while it stands.
struct Holding {
  uint32_t emote = 0;
  uint32_t stance = 0;

  bool operator==(const Holding&) const = default;
};

Holding HoldingOf(const Figure& figure) {
  return {.emote = figure.emote, .stance = figure.stance};
}

// Blends out of what a figure held a frame ago. The server ends an emote
// without a new motion.
void LetGo(Figure& figure, const Holding& held) {
  if (HoldingOf(figure) != held && figure.to == protocol::MOTION_IDLE &&
      figure.to_time > 0.0f) {
    figure.from = figure.to;
    figure.from_time = figure.to_time;
    figure.to_time = 0.0f;
    figure.blend = 0.0f;
  }
  if (figure.to_time <= 0.0f) {
    figure.from_emote = held.emote;
    figure.from_stance = held.stance;
  }
}

Figure Stand(const std::map<uint32_t, Figure>& figures,
             const protocol::Npc& npc, const Content& content, int land,
             float seconds) {
  const NpcTable& table = content.npcs;
  const auto found = figures.find(npc.id());
  Figure figure = found != figures.end() ? found->second : Figure{};
  figure.id = npc.id();
  figure.npc = true;
  figure.kind = npc.kind();
  figure.talks = npc.tells_stories();
  const auto kind = table.kinds.find(npc.kind());
  if (kind != table.kinds.end()) {
    const npcs::Look& look = kind->second.look();
    figure.name = NameOf(kind->second);
    figure.animal = IsAnimal(look, content.monsters);
    figure.color = GetColor(look.color());
    figure.height = look.height();
    figure.features = Features{.skin = look.skin(),
                               .hair_color = look.hair_color(),
                               .hair = static_cast<int>(look.hair())};
    if (look.has_build()) {
      figure.features->build = look.build();
    }
    if (look.has_eyes()) {
      figure.features->eyes = look.eyes();
    }
    if (look.has_eye_lines()) {
      figure.features->eye_lines = look.eye_lines();
    }
    if (look.has_mouth()) {
      figure.features->mouth = look.mouth();
    }
    figure.weapon = look.weapon();
    figure.wearing = {look.wearing().begin(), look.wearing().end()};
    figure.teaches = {kind->second.teaches().begin(),
                      kind->second.teaches().end()};
    figure.sells = {kind->second.sells().begin(), kind->second.sells().end()};
  }
  const factions::Faction* heralded = HeraldOf(content.factions, npc.kind());
  figure.faction = heralded != nullptr ? heralded->id() : 0;
  figure.faction_color = ColorOf(content.factions, figure.faction);
  figure.quests.clear();
  figure.meets.clear();
  for (const auto& [id, quest] : content.quests) {
    if (!TakesPlaceIn(quest, Lands()[land].name)) {
      continue;
    }
    if (quest.giver() == npc.kind()) {
      figure.quests.push_back(id);
    }
    if (std::ranges::contains(quest.meet(), npc.kind(), &quests::Meet::npc)) {
      figure.meets.push_back(id);
    }
  }
  figure.position = {npc.drawn_x(), 0.0f, npc.drawn_z()};
  figure.storey = npc.storey();
  if (found == figures.end()) {
    figure.yaw = npc.yaw();
    figure.bearing = npc.yaw();
  }
  if (npc.heeds() == 0) {
    figure.bearing =
        Turn(figure.bearing, npc.yaw(), Animator::kNpcTurnRate * seconds);
  }
  Stride(figure, npc, seconds);
  const Holding held = HoldingOf(figure);
  figure.emote = npc.emote();
  LetGo(figure, held);
  return figure;
}

}  // namespace

bool Going(protocol::Motion motion) {
  return motion == protocol::MOTION_WALK || motion == protocol::MOTION_RUN ||
         motion == protocol::MOTION_BACK;
}

float HeightOf(const Figure& figure) {
  constexpr float kPerson = 1.9f;
  return (figure.monster || figure.npc) && figure.height > 0.0f ? figure.height
                                                                : kPerson;
}

uint64_t Who(const Figure& figure) {
  const uint64_t kind = figure.monster ? 1 : (figure.npc ? 2 : 0);
  return kind << 32 | figure.id;
}

Features FeaturesOf(const figures::Figures& figures,
                    const protocol::Looks& looks) {
  Features features;
  if (!figures.skins().empty()) {
    features.skin =
        figures.skins(static_cast<int>(looks.skin() % figures.skins_size()));
  }
  if (!figures.hair_colors().empty()) {
    features.hair_color = figures.hair_colors(
        static_cast<int>(looks.hair_color() % figures.hair_colors_size()));
  }
  if (!figures.hairs().empty()) {
    features.hair = static_cast<int>(looks.hair() % figures.hairs_size());
  }
  features.build = looks.build();
  if (looks.has_eyes()) {
    features.eyes = looks.eyes();
  }
  if (looks.has_eye_lines()) {
    features.eye_lines = looks.eye_lines();
  }
  if (looks.has_mouth()) {
    features.mouth = looks.mouth();
  }
  return features;
}

Color ClothColor(const std::vector<uint32_t>& wearing, const ItemTable& items) {
  const auto cloth = [&items](uint32_t id) -> std::optional<Color> {
    const auto item = items.by_id.find(id);
    return item != items.by_id.end() &&
                   item->second.equip().slot() == items::SLOT_BODY &&
                   item->second.look().has_tint()
               ? std::optional(GetColor(item->second.look().tint()))
               : std::nullopt;
  };
  for (const uint32_t id : wearing) {
    if (const std::optional<Color> worn = cloth(id)) {
      return *worn;
    }
  }
  for (const items::Stack& stack : items.starting) {
    if (const std::optional<Color> plain = cloth(stack.item())) {
      return *plain;
    }
  }
  return WHITE;
}

bool PetWades(bool there, float depth) {
  constexpr float kLeaves = 0.25f;
  constexpr float kReturns = 0.1f;
  return depth < (there ? kLeaves : kReturns);
}

Vector3 HeelOf(const Figure& owner) {
  return {owner.position.x - kPetNear * std::sin(owner.yaw), owner.position.y,
          owner.position.z - kPetNear * std::cos(owner.yaw)};
}

void Heel(Figure& pet, const Figure& owner, float seconds) {
  const bool called = owner.pets && owner.to == protocol::MOTION_IDLE;
  const float near = called ? kPetInReach : kPetNear;
  if (pet.id != owner.id ||
      std::hypot(owner.position.x - pet.position.x,
                 owner.position.z - pet.position.z) > kPetReach) {
    pet.id = owner.id;
    pet.position = HeelOf(owner);
    pet.yaw = owner.yaw;
    pet.speed = 0.0f;
  }
  const float dx = owner.position.x - pet.position.x;
  const float dz = owner.position.z - pet.position.z;
  float behind = std::hypot(dx, dz) - near;
  float way = std::atan2(dx, dz);
  // Walks ahead of an owner who comes towards it backwards.
  const bool clears =
      owner.to == protocol::MOTION_BACK && behind < kPetSetOff - kPetNear;
  if ((called && behind < -kPetTooNear) || clears) {
    way += std::numbers::pi_v<float>;
    behind = -behind;
  }
  const float leads = clears                              ? kBackSpeed
                      : owner.to == protocol::MOTION_RUN  ? kRunSpeed
                      : owner.to == protocol::MOTION_WALK ? kWalkSpeed
                                                          : 0.0f;
  const float sets_off = called ? kPetTooNear : kPetSetOff - kPetNear;
  const bool waits =
      leads == 0.0f && behind <= (pet.speed > 0.0f ? 0.05f : sets_off);
  float speed = 0.0f;
  if (!waits) {
    const float slowest = called ? kWalkSpeed : kPetSlowest;
    speed = std::clamp(leads + kPetCatchesUp * behind,
                       leads > 0.0f ? 0.0f : slowest, kPetFastest);
  }
  pet.speed += std::clamp(speed - pet.speed, -kPetBrakes * seconds,
                          kPetSpeedsUp * seconds);
  protocol::Motion motion = protocol::MOTION_IDLE;
  if (pet.speed > 0.1f) {
    motion =
        pet.speed > (pet.to == protocol::MOTION_RUN ? kPetTrots : kPetGallops)
            ? protocol::MOTION_RUN
            : protocol::MOTION_WALK;
  }
  const bool petted = called && motion == protocol::MOTION_IDLE &&
                      std::cos(way - pet.yaw) > kPetFaces;
  const auto clock = [&](protocol::Motion of) {
    return of == protocol::MOTION_RUN
               ? seconds * StrideRate(pet.speed, kRunSpeed)
           : of == protocol::MOTION_WALK
               ? seconds * StrideRate(pet.speed, kWalkSpeed)
               : seconds;
  };
  pet.from_time += clock(pet.from);
  pet.to_time += clock(pet.to);
  if (motion != pet.to || petted != pet.petted) {
    pet.from = pet.to;
    pet.from_time = pet.to_time;
    pet.from_petted = pet.petted;
    pet.to = motion;
    pet.to_time = 0.0f;
    pet.petted = petted;
    pet.blend = 0.0f;
  }
  pet.blend = std::min(pet.blend + seconds / Animator::kBlendTime, 1.0f);
  if (called ||
      (motion != protocol::MOTION_IDLE && (clears || behind > 0.0f))) {
    pet.yaw = Turn(pet.yaw, way, Animator::kTurnRate * seconds);
  }
  if (motion == protocol::MOTION_IDLE) {
    return;
  }
  // Along the pet's body, and no closer than half the distance that it keeps.
  const float step =
      std::min(pet.speed * seconds * std::max(0.0f, std::cos(way - pet.yaw)),
               std::max(0.0f, behind + 0.5f * near));
  pet.position.x += step * std::sin(pet.yaw);
  pet.position.z += step * std::cos(pet.yaw);
}

float TurnToPet(const Figure& owner, const Figure& pet, float turned,
                float seconds) {
  const bool pets = owner.pets && owner.to == protocol::MOTION_IDLE;
  const float to_pet = std::atan2(pet.position.x - owner.position.x,
                                  pet.position.z - owner.position.z);
  // From the last turn, since a pet right behind the owner is as far to the
  // left as to the right.
  return Turn(turned, pets ? to_pet - owner.yaw : 0.0f, kTurnsToPet * seconds);
}

const Figure* PettedBy(const Figure& owner,
                       const std::vector<Figure>& figures) {
  if (!owner.pets || owner.to != protocol::MOTION_IDLE) {
    return nullptr;
  }
  const Figure* nearest = nullptr;
  float least = kStrokeReach;
  for (const Figure& figure : figures) {
    const float away = std::hypot(figure.position.x - owner.position.x,
                                  figure.position.z - owner.position.z);
    if (figure.animal && figure.storey == owner.storey && away <= least) {
      nearest = &figure;
      least = away;
    }
  }
  return nearest;
}

void RaiseToHand(Figure& animal, Petting& petting, bool petted, float seconds) {
  if (animal.to != protocol::MOTION_IDLE) {
    petting = {};
    return;
  }
  if (petted != petting.on) {
    petting.on = petted;
    petting.blend = 0.0f;
    if (petted) {
      petting.time = 0.0f;
      petting.hearts = 0;
    }
  }
  petting.time += seconds;
  petting.blend =
      std::min(petting.blend + seconds / Animator::kBlendTime, 1.0f);
  if (petted) {
    animal.from = protocol::MOTION_IDLE;
    animal.from_time = animal.to_time;
    animal.from_petted = false;
    animal.to_time = petting.time;
    animal.petted = true;
    animal.blend = petting.blend;
  } else if (petting.blend < 1.0f) {
    animal.from = protocol::MOTION_IDLE;
    animal.from_time = petting.time;
    animal.from_petted = true;
    animal.blend = petting.blend;
  }
}

namespace {

// Wets and burns the figure by the `depth` of the water, and dries it.
void Soak(Figure& figure, float seconds) {
  // Seconds.
  constexpr float kDries = 20.0f;
  constexpr float kChars = 0.7f;
  constexpr float kCools = 12.0f;
  // Over the head of a swimmer with an arm up.
  constexpr float kWhole = 2.5f;
  const float reach = figure.swim != Swim::kNone ? kWhole : figure.depth;
  if (figure.lava) {
    figure.charred = std::min(figure.charred + seconds / kChars, 1.0f);
    figure.wet = figure.soaked = 0.0f;
    return;
  }
  figure.charred = std::max(figure.charred - seconds / kCools, 0.0f);
  if (reach > 0.0f && reach >= figure.soaked) {
    figure.soaked = reach;
    figure.wet = 1.0f;
    return;
  }
  figure.wet = std::max(figure.wet - seconds / kDries, 0.0f);
  figure.soaked = figure.wet > 0.0f ? figure.soaked : 0.0f;
}

}  // namespace

void Immerse(Figure& figure, const Terrain& terrain, float elevation,
             float seconds) {
  const Position at = terrain.Clamped({.x = figure.position.x,
                                       .z = figure.position.z,
                                       .storey = figure.storey,
                                       .height = elevation});
  const float was = figure.elevation;
  figure.elevation = at.height.metres();
  figure.depth = terrain.Depth(at);
  figure.lava = figure.depth > 0.0f && terrain.shape().liquid.lava();
  figure.swim = !terrain.Swims(at)  ? Swim::kNone
                : terrain.Dives(at) ? Swim::kUnder
                                    : Swim::kSurface;
  Soak(figure, seconds);
  const float floats = terrain.shape().liquid.floats;
  figure.afloat =
      floats > 0.0f
          ? std::clamp((figure.depth - floats) / kFloating + 1.0f, 0.0f, 1.0f)
          : 0.0f;
  if (figure.swim == Swim::kNone) {
    figure.climb = 0.0f;
    figure.hangs = 0.0f;
    return;
  }
  // No deeper than the bed.
  figure.hangs =
      std::clamp(terrain.Rest(at) - terrain.Height(at), 0.0f, kHangs);
  if (seconds > 0.0f) {
    figure.climb = Lerp(figure.climb, (figure.elevation - was) / seconds,
                        1.0f - std::exp(-kClimbRate * seconds));
  }
  const Stroke stroke = StrokeOf(figure);
  const float hertz =
      Lerp(Lerp(kSwims, kCrawls, stroke.crawl), kDives, stroke.dive);
  figure.strokes += Lerp(kTreads, hertz, stroke.share) * seconds;
}

Vector3 OnBody(const Figure& figure, float along) {
  constexpr float kMan = 1.8f;
  const Stroke stroke = StrokeOf(figure);
  const float share = figure.height > 0.0f ? figure.height / kMan : 1.0f;
  const float tipped = figure.afloat * stroke.pitch;
  const float ahead = along * share * std::sin(tipped);
  return {figure.position.x + ahead * std::sin(figure.yaw),
          figure.position.y + kWaist * share + figure.afloat * stroke.lift +
              along * share * std::cos(tipped),
          figure.position.z + ahead * std::cos(figure.yaw)};
}

// Wings open in a jump and carry from the top on. Riders beat out of step.
//
//   climbs    beat beat beat beat          fast and deep
//   holds     beat  beat  beat             slow
//   level     beat beat beat ---glide---   over and over
//   sinks     ---sink---
void Beat(Leap& leap, uint32_t id, bool goes, float seconds) {
  // Beats per second, and the share of the whole beat.
  struct Flap {
    float pace = 0.0f;
    float deep = 0.0f;
  };
  constexpr Flap kClimb = {1.15f, 1.0f};
  constexpr Flap kHold = {0.7f, 0.72f};
  constexpr Flap kLevel = {0.95f, 0.8f};
  // Seconds.
  constexpr float kJump = 0.3f;
  constexpr float kOpens = 0.4f;
  constexpr float kFolds = 1.0f;
  constexpr float kBeats = 3.0f / kLevel.pace;
  constexpr float kGlides = 2.2f;
  // m/s, and 1/s.
  constexpr float kClimbs = 1.0f;
  constexpr float kBlends = 5.0f;
  // Of a beat, between two riders with ids in a row.
  constexpr float kApart = 0.618f;
  if (leap.open <= 0.0f) {
    leap.wings = leap.beating = leap.level = 0.0f;
    leap.beats = std::fmod(kApart * static_cast<float>(id % 1000), 1.0f);
    leap.pace = kClimb.pace;
  }
  const float share = 1.0f - std::exp(-kBlends * seconds);
  leap.wings =
      Lerp(leap.wings, leap.aloft && leap.up > kJump ? 1.0f : 0.0f, share);
  leap.open = std::clamp(
      leap.open + (leap.aloft ? seconds / kOpens : -seconds / kFolds), 0.0f,
      1.0f);
  if (leap.open <= 0.0f) {
    return;
  }
  Flap flap = goes ? kLevel : kHold;
  const bool level = goes && std::abs(leap.climb) < kClimbs;
  leap.level = level ? leap.level + seconds : 0.0f;
  if (!leap.aloft || leap.climb < -kClimbs ||
      std::fmod(leap.level, kBeats + kGlides) > kBeats) {
    flap.deep = 0.0f;
  } else if (leap.climb > kClimbs) {
    flap = kClimb;
  }
  leap.pace = Lerp(leap.pace, flap.pace, share);
  leap.beating = Lerp(leap.beating, flap.deep, share);
  leap.beats += leap.pace * seconds;
}

// Low over water, the claws trail in it.
void Skim(Leap& leap, bool low, float seconds) {
  // Seconds.
  constexpr float kDips = 0.6f;
  leap.dips =
      std::clamp(leap.dips + (low ? seconds : -seconds) / kDips, 0.0f, 1.0f);
}

// Over water that is too deep to stand in, at the lowest that wings go.
bool SkimsWater(const Figure& figure, const Terrain& terrain) {
  // Meters over the surface. The lowest flight is 0.3 m under it.
  constexpr float kLow = 1.3f;
  const SwimRules& liquid = terrain.shape().liquid;
  return figure.leap.aloft && figure.leap.wings > 0.5f && Going(figure.to) &&
         !liquid.lava() && figure.storey == 0 &&
         figure.soles < Terrain::kSeaLevel + kLow &&
         terrain.Height(figure.position.x, figure.position.z) <
             Terrain::kSeaLevel - liquid.floats;
}

void Soar(Figure& figure, const Terrain& terrain, float seconds, bool winged,
          bool seated) {
  const Position at{.x = figure.position.x,
                    .z = figure.position.z,
                    .storey = figure.storey,
                    .height = figure.elevation};
  Leap& leap = figure.leap;
  const float was = std::exchange(figure.soles, terrain.Level(at));
  bool aloft = false;
  if (figure.elevation > kClear && !seated) {
    const std::optional<Room> room =
        terrain.RoomAt(at.storey, at.x, at.z, figure.soles);
    aloft = !room || figure.soles > room->under + kClear;
  }
  leap.up += seconds;
  leap.down += seconds;
  if (seconds <= 0.0f) {
    return;
  }
  const float speed = (figure.soles - was) / seconds;
  if (aloft && !leap.aloft) {
    leap.climb = std::clamp(speed, -kFastest, kFastest);
    leap.fell = leap.climb <= 0.0f;
    leap.up = leap.fell ? Leap::kFell : 0.0f;
    leap.ran = Going(figure.to);
    ++leap.count;
  } else if (!aloft && leap.aloft) {
    leap.down = 0.0f;
    leap.impact = std::clamp(-leap.climb / kFastest, 0.0f, 1.0f);
  } else if (aloft) {
    leap.climb = Lerp(leap.climb, std::clamp(speed, -kFastest, kFastest),
                      1.0f - std::exp(-kLeapRate * seconds));
  }
  leap.aloft = aloft;
  if (winged) {
    Beat(leap, figure.id, Going(figure.to), seconds);
    Skim(leap, SkimsWater(figure, terrain), seconds);
  }
  leap.tilt = Lerp(leap.tilt, aloft ? kTilts * leap.climb : 0.0f,
                   1.0f - std::exp(-kTiltRate * seconds));
}

void SetOff(Figure& figure, uint32_t dashes, float yaw, Vector3 was,
            float seconds) {
  Rush& rush = figure.rush;
  rush.since += seconds;
  rush.due = std::max(rush.due - seconds, 0.0f);
  if (std::exchange(rush.told, dashes) < dashes) {
    rush.due = kDue;
  }
  const float way =
      std::hypot(figure.position.x - was.x, figure.position.z - was.z);
  if (rush.due > 0.0f && (figure.you || way > kSetsOff * seconds)) {
    rush.due = 0.0f;
    rush.since = 0.0f;
    ++rush.count;
  }
  if (rush.since < kTurnsFor) {
    figure.yaw = Turn(figure.yaw, yaw, kDashTurn * seconds);
  }
}

Stroke StrokeOf(const Figure& figure) {
  const float to = Going(figure.to) ? 1.0f : 0.0f;
  const float from = Going(figure.from) ? 1.0f : 0.0f;
  const float ahead = Lerp(from, to, figure.blend);
  const float up = std::clamp(figure.climb / kFullClimb, -1.0f, 1.0f);
  const float share = std::min(std::hypot(ahead, up), 1.0f);
  const float sunken = std::clamp(-figure.elevation / kSunken, 0.0f, 1.0f);
  const float fast =
      Lerp(figure.from == protocol::MOTION_RUN ? 1.0f : 0.0f,
           figure.to == protocol::MOTION_RUN ? 1.0f : 0.0f, figure.blend);
  const float crawl = fast * (1.0f - sunken);
  const float most =
      Lerp(Lerp(kSurfacePitch, kCrawlPitch, crawl), kDivePitch, sunken);
  return {.share = share,
          .crawl = crawl,
          .dive = std::max(fast * sunken, std::abs(up)),
          .pitch =
              Lerp(kTreadPitch,
                   std::clamp(std::atan2(ahead, up), kTreadPitch, most), share),
          .lift = Lerp(-figure.hangs, Lerp(kRides, kCrawlRides, crawl), share) *
                  (1.0f - sunken)};
}

std::vector<uint32_t> Animator::Dressed(const protocol::Player& player) const {
  std::vector<uint32_t> wearing(player.wearing().begin(),
                                player.wearing().end());
  const auto faction = content_.factions.find(player.faction());
  return battle_ && faction != content_.factions.end()
             ? InUniform(faction->second, content_.items, std::move(wearing))
             : wearing;
}

namespace {

// Share of the figure that has crumbled, which runs back as it rises. A tower
// collapses in place of it.
float Crumbled(const Figure& figure, const rig::Rig& rig) {
  if (figure.tower) {
    return 0.0f;
  }
  if (figure.to != protocol::MOTION_DEAD) {
    return 1.0f - figure.rise;
  }
  const auto& death = rig.death().keys();
  const float fall =
      death.empty() ? 0.0f
                    : static_cast<float>(death.rbegin()->at_ms()) / 1000.0f;
  return std::clamp((figure.to_time - Animator::kCrumbleFrom) /
                        (fall + Animator::kLieStill - Animator::kCrumbleFrom),
                    0.0f, 1.0f);
}

// Takes the look and the times of the kind, and of the skill in use.
void Describe(Figure& figure, const monsters::Kind& kind,
              const protocol::Monster& monster) {
  figure.name = figure.corrupted ? CorruptedNameOf(kind) : NameOf(kind);
  const monsters::Look& look = kind.look();
  figure.color = look.has_tint() ? GetColor(look.tint()) : WHITE;
  figure.height = look.height();
  figure.girth = kind.fight().girth();
  figure.swing = static_cast<float>(kind.fight().swing_ms()) / 1000.0f;
  figure.hit = static_cast<float>(kind.fight().hit_ms()) / 1000.0f;
  const monsters::Skill* skill = SkillOf(kind, monster.skill());
  if (skill != nullptr && figure.to == protocol::MOTION_SKILL) {
    figure.cast = static_cast<float>(skill->telegraph_ms()) / 1000.0f;
    figure.cast_arc =
        DEG2RAD * (skill->shape() == monsters::CONE ? skill->arc() : 360.0f);
  }
  figure.peaceful = kind.peaceful();
  figure.tower = look.tower();
  figure.barrier = look.barrier();
  figure.spider = look.spider();
  figure.bones = look.bones();
}

// Marks the bosses inside a standing barrier.
void Enclose(std::vector<Figure>& figures) {
  for (const Figure& barrier : figures) {
    if (!barrier.barrier || barrier.to == protocol::MOTION_DEAD) {
      continue;
    }
    for (Figure& boss : figures) {
      if (boss.phase != 0 && boss.storey == barrier.storey &&
          Vector3Distance(boss.position, barrier.position) < barrier.girth) {
        boss.enclosed = true;
      }
    }
  }
}

}  // namespace

Figure Animator::PlayerOf(const protocol::Player& player, bool you,
                          float seconds, const WorldGround* ground) const {
  Figure figure =
      Follow(players_, player, player.skill(), player.casts(), seconds);
  figure.name = player.name();
  figure.guild = player.guild();
  figure.faction = player.faction();
  figure.faction_color = ColorOf(content_.factions, player.faction());
  figure.you = you;
  const auto was = players_.find(player.id());
  if (was != players_.end()) {
    SetOff(figure, player.dashes(), player.yaw(), was->second.position,
           seconds);
  } else {
    figure.rush.told = player.dashes();
  }
  figure.harvesting = player.harvesting();
  // The tool is gone as it's put away, with the weapon on the back again.
  if (IsTool(content_.items, figure.weapon) &&
      player.weapon() != figure.weapon) {
    figure.stows[0] = kStowed;
  }
  figure.weapon = player.weapon();
  figure.wearing = Dressed(player);
  figure.color = ClothColor(figure.wearing, content_.items);
  figure.target = player.target();
  figure.target_player = player.target_player();
  const Holding held = HoldingOf(figure);
  figure.emote = player.emote();
  const auto struck = content_.emotes.find(figure.emote);
  figure.pets = struck != content_.emotes.end() && struck->second.needs_pet();
  figure.burning = Afflicted(player, protocol::AFFLICTION_BURNING);
  figure.fishing.reset();
  figure.stance = 0;
  if (player.has_fishing()) {
    figure.fishing = Vector3{Metres(player.fishing().x_cm()), 0.0f,
                             Metres(player.fishing().z_cm())};
    figure.stance = content_.skills.fishing.wait();
  }
  LetGo(figure, held);
  if (ground != nullptr) {
    const Terrain& terrain = ground->At(figure.position.x, figure.position.z);
    Immerse(figure, terrain, player.drawn_height(), seconds);
    // Until the feet are on the ground again.
    const bool seated =
        SitsOnSeat(content_.emotes, figure.emote) ||
        (figure.blend < 1.0f && SitsOnSeat(content_.emotes, figure.from_emote));
    const bool winged =
        std::ranges::any_of(figure.wearing, [this](uint32_t id) {
          const auto item = content_.items.by_id.find(id);
          return item != content_.items.by_id.end() &&
                 item->second.mount().has_wings();
        });
    Soar(figure, terrain, seconds, winged, seated);
  }
  Handle(figure,
         was != players_.end() && figure.health < was->second.health &&
             figure.max_health == was->second.max_health,
         InHandOf(content_, figure), seconds);
  figure.features =
      player.has_looks()
          ? std::optional(FeaturesOf(content_.figures, player.looks()))
          : std::nullopt;
  figure.dissolve = Crumbled(figure, content_.rig);
  return figure;
}

Figure Animator::MonsterOf(const protocol::Monster& monster,
                           const std::map<uint32_t, Figure>& players,
                           float seconds, const WorldGround* ground) const {
  const auto kind = content_.monsters.kinds.find(monster.kind());
  const bool known = kind != content_.monsters.kinds.end();
  const uint32_t cast = known && monster.motion() == protocol::MOTION_SKILL
                            ? CastOf(content_, kind->second, monster.skill())
                            : 0;
  Figure figure = Follow(monsters_, monster, cast, 0, seconds);
  if (ground != nullptr) {
    Immerse(figure, ground->At(figure.position.x, figure.position.z), 0.0f,
            seconds);
  }
  figure.monster = true;
  figure.kind = monster.kind();
  figure.phase = monster.phase();
  figure.burning = Afflicted(monster, protocol::AFFLICTION_BURNING);
  figure.chilled = Afflicted(monster, protocol::AFFLICTION_CHILLED);
  figure.corrupted = monster.corrupted();
  figure.faction = monster.faction();
  figure.faction_color = ColorOf(content_.factions, monster.faction());
  if (known) {
    Describe(figure, kind->second, monster);
    Aim(figure, players, kind->second, monster, seconds);
    if (figure.aim && ground != nullptr) {
      const auto height = [&](const Vector3& at) {
        return ground->At(at.x, at.z)
            .Height({.x = at.x, .z = at.z, .storey = figure.storey});
      };
      figure.aim->y = height(*figure.aim) - height(figure.position);
    }
  }
  if (figure.faction_color.a != 0) {
    figure.color = figure.faction_color;
  }
  figure.dissolve = Crumbled(figure, content_.rig);
  return figure;
}

std::vector<Figure> Animator::Update(const protocol::World& world,
                                     float seconds, const WorldGround* ground) {
  std::map<uint32_t, Figure> players;
  std::map<uint32_t, Figure> monsters;
  std::map<uint32_t, Figure> npcs;
  std::vector<Figure> figures;
  for (const protocol::Player& player : world.players()) {
    figures.push_back(
        PlayerOf(player, player.id() == world.you(), seconds, ground));
    players[player.id()] = figures.back();
  }
  for (const protocol::Monster& monster : world.monsters()) {
    figures.push_back(MonsterOf(monster, players, seconds, ground));
    monsters[monster.id()] = figures.back();
  }
  for (const protocol::Npc& npc : world.npcs()) {
    figures.push_back(
        Stand(npcs_, npc, content_, static_cast<int>(world.land()), seconds));
    npcs[npc.id()] = figures.back();
  }
  Enclose(figures);
  players_ = std::move(players);
  monsters_ = std::move(monsters);
  npcs_ = std::move(npcs);
  return figures;
}

void Animator::Forget() {
  players_.clear();
  monsters_.clear();
  npcs_.clear();
}

}  // namespace nanommo
