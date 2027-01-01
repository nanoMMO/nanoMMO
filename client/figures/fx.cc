#include "client/figures/fx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>
#include "google/protobuf/repeated_ptr_field.h"

#include "client/figures/arts.h"
#include "client/figures/cover.h"
#include "client/figures/moves.h"
#include "client/render/picking.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};

// Of Leap::impact, for dust.
constexpr float kHard = 0.4f;

// The others' casts show fewer pieces the farther they are, down to a quarter
// at kSeen. In meters.
constexpr float kSeen = 60.0f;

// Above the ground's own arts, in meters.
constexpr float kOverGround = 0.15f;

float Seconds(uint32_t ms) { return static_cast<float>(ms) / 1000.0f; }

// `fx` is only drawn where a look has no art, as the splash of fishing.
const google::protobuf::RepeatedPtrField<skills::Fx>& Drawn(
    const skills::Look& look) {
  return look.art().empty() ? look.fx() : look.art();
}

// How an art lies on the grass, `age` seconds after its start.
std::optional<Foot> FootOf(const skills::Fx& fx, Vector3 middle, float size,
                           float age) {
  const Vector2 at{middle.x, middle.z};
  const float span = Seconds(fx.for_ms());
  const float life = span + Seconds(fx.stay_ms());
  switch (fx.kind()) {
    case skills::Fx::SHOCK: {
      const float front = size * EaseOut(std::min(age / span, 1.0f));
      return Foot{.at = at,
                  .radius = front + 0.2f,
                  .weight = 0.25f * (1.0f - age / life),
                  .inner = std::max(front - 1.0f, 0.0f)};
    }
    case skills::Fx::FRACTURE:
    case skills::Fx::SNOWFLAKE:
    case skills::Fx::ROOTS: {
      const float flat = std::max(Seconds(fx.drawn_ms()), 0.12f);
      // It's flat for as long as there's a pattern to see on the ground.
      return Foot{.at = at,
                  .radius = size * EaseOut(std::min(age / flat, 1.0f)),
                  .weight = std::min(3.0f * (1.0f - age / life), 1.0f)};
    }
    case skills::Fx::FIREBALL:
    case skills::Fx::GEODE:
      // The gust leans the grass outward and lets it stand up again.
      return Foot{.at = at,
                  .radius = 1.4f * size * EaseOut(std::min(age / 0.1f, 1.0f)),
                  .weight = 0.4f * std::exp(-2.5f * age)};
    case skills::Fx::WHIRL:
      return Foot{.at = at,
                  .radius = 0.8f * size,
                  .weight = 0.7f * std::min(3.0f * (1.0f - age / life), 1.0f)};
    default:
      return std::nullopt;
  }
}

// These stay with a monster that moves. The others stay on the ground.
bool Follows(skills::Fx::Kind kind) {
  switch (kind) {
    case skills::Fx::LETTER:
    case skills::Fx::HOLE:
    case skills::Fx::PULL:
    case skills::Fx::ARCS:
    case skills::Fx::LIGHT:
      return true;
    default:
      return false;
  }
}

// Factor on the size, for monsters that stand close to each other. `room` is
// that of what lies on the ground.
float Shrunk(skills::Fx::Kind kind, float room) {
  switch (kind) {
    case skills::Fx::SNOWFLAKE:
    case skills::Fx::FRACTURE:
    case skills::Fx::ROOTS:
    case skills::Fx::SCORCH:
      return room;
    case skills::Fx::FIREBALL:
    case skills::Fx::RIFT:
    case skills::Fx::LETTER:
    case skills::Fx::HOLE:
      return std::sqrt(room);
    default:
      return 1.0f;
  }
}

}  // namespace

Fx::Fx(const SkillTable& skills, const ItemTable& items, skills::Fx dust)
    : skills_(skills.by_id),
      made_(skills.made),
      dust_(std::move(dust)),
      streaks_(items) {
  for (const auto& [id, item] : items.by_id) {
    if (item.has_weapon()) {
      weapons_[id] = item.weapon();
    }
  }
  skills_.insert(skills.designs.begin(), skills.designs.end());
  for (const auto& [id, part] : skills.parts) {
    if (part.kind() == skills::Part::ELEMENT) {
      elements_[id] = GetColor(part.color());
    }
  }
  casting_ = skills.fishing.cast();
  biting_ = skills.fishing.bite();
}

Fx::~Fx() = default;

float Fx::EndOf(const skills::Skill& skill) {
  float end = 0.0f;
  for (const auto* list : {&skill.look().fx(), &skill.look().art()}) {
    for (const skills::Fx& fx : *list) {
      end = std::max(end, Seconds(fx.from_ms() + fx.for_ms() + fx.stay_ms()));
    }
  }
  if (!skill.look().move().keys().empty()) {
    end = std::max(
        end, static_cast<float>(skill.look().move().keys().rbegin()->at_ms()) /
                     1000.0f +
                 kRibbon);
  }
  if (!skill.look().spots().empty()) {
    end = std::max(end,
                   Seconds(skill.look().spots().rbegin()->at_ms()) + kArrives);
  }
  return end;
}

const skills::Skill* Fx::SkillOf(uint32_t id) const {
  if (const auto found = skills_.find(id); found != skills_.end()) {
    return &found->second;
  }
  return IsMade(id) && made_ != nullptr ? made_->Find(id) : nullptr;
}

void Fx::Raise(const skills::Fx& dust, Vector3 at, float wait) {
  loose_.push_back({.art = dust, .at = at, .age = -wait, .seed = ++seeds_});
}

void Fx::Celebrate(const skills::Celebration& celebration,
                   const Figure& figure) {
  for (const skills::Fx& art : celebration.art()) {
    loose_.push_back({.art = art,
                      .at = figure.position,
                      .age = -Seconds(art.from_ms()),
                      .seed = ++seeds_,
                      .with = art.at() == skills::Fx::PLAYER ? Who(figure) : 0,
                      .yours = figure.you});
  }
}

void Fx::Age(const std::vector<Figure>& figures, float seconds) {
  for (Loose& loose : loose_) {
    if (loose.with != 0) {
      const auto figure = std::ranges::find(figures, loose.with, &Who);
      loose.at = figure != figures.end() ? figure->position : loose.at;
    }
    const bool waited = loose.age <= 0.0f;
    loose.age += seconds;
    if (waited && loose.age > 0.0f && loose.art.kind() == skills::Fx::SHOCK) {
      shocks_.push_back({.at = loose.at, .reach = loose.art.size()});
    }
  }
  std::erase_if(loose_, [](const Loose& loose) {
    return loose.age > Seconds(loose.art.for_ms() + loose.art.stay_ms());
  });
}

void Fx::Update(const std::vector<Figure>& figures, float seconds) {
  misses_.Update(seconds);
  anglers_.clear();
  for (const Figure& figure : figures) {
    if (figure.fishing && !figure.monster && !figure.npc) {
      anglers_.push_back(figure);
    }
  }
  Age(figures, seconds);
  for (const Figure& figure : figures) {
    if (figure.leap.down <= 0.0f && figure.leap.impact > kHard &&
        figure.elevation <= 0.0f && figure.depth <= 0.0f && dust_.count() > 0) {
      Raise(dust_, figure.position);
    }
  }
  streaks_.Update(figures, seconds);
  for (auto& [id, cast] : casts_) {
    cast.clock += seconds;
  }
  for (const Figure& figure : figures) {
    if (figure.monster || figure.npc || figure.to != protocol::MOTION_SKILL) {
      continue;
    }
    const skills::Skill* skill = SkillOf(figure.to_skill);
    if (skill == nullptr) {
      continue;
    }
    auto [found, fresh] = casts_.try_emplace(figure.id);
    Cast& cast = found->second;
    if (fresh || cast.figure.to_skill != figure.to_skill ||
        figure.to_time < cast.clock - seconds) {
      cast = Cast{.seed = ++seeds_, .end = EndOf(*skill)};
    }
    cast.figure = figure;
    if (figure.harvested) {
      cast.harvested = figure.harvested;
    }
    cast.clock = figure.to_time;
    // The fx still land where a killed monster fell, and a blast stays where
    // its first hit was.
    const bool settled = skill->effect().blast() > 0.0f && !cast.landed.empty();
    for (const Figure& other : figures) {
      if (!settled && Picked(other, figure.target, figure.target_player)) {
        cast.target = other.position;
        cast.risen = IsMade(figure.to_skill) ? other.lift : 0.0f;
      }
    }
  }
  // Drops hits and shocks from before the figure came into view, and those of a
  // cast that ended before its swing.
  constexpr float kLate = 0.15f;
  for (auto& [id, cast] : casts_) {
    const skills::Skill& skill = *SkillOf(cast.figure.to_skill);
    MarkTargets(cast, skill, figures);
    for (int index = 0; index < skill.look().art_size(); ++index) {
      const skills::Fx& fx = skill.look().art(index);
      const float from = Seconds(fx.from_ms());
      if (fx.kind() != skills::Fx::SHOCK || from <= cast.heard ||
          from > cast.clock || cast.clock - from >= kLate) {
        continue;
      }
      for (const ArtPlace& place : FeetOf(cast, index)) {
        shocks_.push_back({.at = place.at, .reach = place.size});
      }
    }
    cast.heard = cast.clock;
    const items::Weapon* weapon = WeaponOf(cast.figure);
    const std::vector<Beat> blows = BeatsOf(skill, weapon);
    while (cast.landed.size() < blows.size() &&
           cast.clock >= blows[cast.landed.size()].at) {
      const float late = cast.clock - blows[cast.landed.size()].at;
      Contact contact = {
          .player = cast.figure.id,
          .skill = cast.figure.to_skill,
          .weapon = cast.figure.weapon,
          .beat = static_cast<int>(cast.landed.size()),
          .beats = static_cast<int>(blows.size()),
          .weight = blows[cast.landed.size()].weight,
          .struck = StruckBy(skill, weapon, cast.figure, figures,
                             static_cast<int>(cast.landed.size())),
          .rivals =
              RivalsStruckBy(skill, weapon, cast.figure, figures,
                             static_cast<int>(cast.landed.size()), battle_)};
      misses_.TakeFrom(contact);
      cast.struck.insert(contact.struck.begin(), contact.struck.end());
      cast.rivals.insert(contact.rivals.begin(), contact.rivals.end());
      cast.landed.push_back(!contact.struck.empty() || !contact.rivals.empty());
      if (late < kLate) {
        contacts_.push_back(std::move(contact));
      }
    }
    cast.time = cast.clock - Lag(cast);
    cast.figure.to_time = cast.time;
    Perches(cast, skill, figures);
    Behold(cast, figures);
    if (cast.path.empty() || cast.path.back().first < cast.time) {
      cast.path.emplace_back(cast.time, cast.figure.position);
    }
    while (cast.path.size() > 2 &&
           cast.path[1].first < cast.time - kGhostGap * 10.0f) {
      cast.path.pop_front();
    }
  }
  std::erase_if(casts_, [&](const auto& entry) {
    const Cast& cast = entry.second;
    return cast.time > cast.end;
  });
}

void Fx::Perches(Cast& cast, const skills::Skill& skill,
                 const std::vector<Figure>& figures) const {
  const auto& spots = skill.look().spots();
  const Figure& caster = cast.figure;
  const bool fresh = cast.perches.empty();
  cast.perches.resize(spots.size());
  for (int i = 0; i < spots.size(); ++i) {
    Perch& perch = cast.perches[i];
    perch.at = Seconds(spots[i].at_ms());
    perch.home = spots[i].home();
    const bool left =
        i + 1 < spots.size() && cast.time >= Seconds(spots[i + 1].at_ms());
    if (left && !fresh) {
      continue;
    }
    if (perch.home) {
      perch.place = {.at = caster.position, .yaw = caster.yaw, .spot = i + 1};
      continue;
    }
    const bool arrived = cast.time >= perch.at && perch.target != 0;
    uint32_t target = arrived ? perch.target : caster.target;
    if (skill.effect().hops() && !arrived) {
      target = HopOf(skill, caster, figures, i).value_or(caster.target);
    }
    const auto found = std::ranges::find_if(figures, [&](const Figure& other) {
      return Picked(other, target, caster.target_player);
    });
    if (found != figures.end()) {
      perch.target = target;
      perch.mark = around_.mark
                       ? around_.mark(*found)
                       : Stature{.at = found->position, .yaw = found->yaw};
    } else if (fresh || perch.place.spot == 0) {
      // Nothing to strike at, such as a target that has gone since.
      perch.mark = {
          .at = cast.target.value_or(Vector3Add(
              caster.position, Vector3Scale(AheadOf(caster.yaw), 1.5f)))};
    }
    const Terrain* terrain =
        around_.terrain ? around_.terrain(perch.mark.at) : nullptr;
    perch.place = FitSpot(spots[i], perch.mark, caster.position, terrain);
    perch.place.spot = i + 1;
  }
}

void Fx::Learn(Cast& cast, const std::set<uint64_t>& struck,
               const std::vector<Figure>& figures) const {
  std::vector<uint64_t> fresh;
  for (const Figure& other : figures) {
    const uint64_t who = Who(other);
    const auto known = cast.known.find(who);
    if (known != cast.known.end()) {
      known->second.at = other.position;
    } else if (struck.contains(who)) {
      const Stature body = around_.mark ? around_.mark(other) : Stature{};
      // 1 for a body up to 0.8 m long, and 2.2 for one of 4 m.
      cast.known[who] = {
          .who = who,
          .at = other.position,
          .height = body.height,
          .scale = std::clamp((body.half_long + 0.9f) / 1.3f, 1.0f, 2.2f)};
      fresh.push_back(who);
    }
  }
  // In meters between two, for arts at their full size and at the smallest.
  constexpr float kApart = 5.5f;
  constexpr float kSmallest = 0.5f;
  for (const uint64_t who : fresh) {
    Mark& mark = cast.known[who];
    for (const auto& [other, beside] : cast.known) {
      if (other != who) {
        mark.room = std::min(
            mark.room,
            std::max(Vector3Distance(mark.at, beside.at) / kApart, kSmallest));
      }
    }
  }
}

void Fx::MarkTargets(Cast& cast, const skills::Skill& skill,
                     const std::vector<Figure>& figures) const {
  // Above these an area skill would cover the screen.
  constexpr std::size_t kMost = 6;
  constexpr std::size_t kMostOfOthers = 3;
  const std::size_t most = cast.figure.you ? kMost : kMostOfOthers;
  const items::Weapon* weapon = WeaponOf(cast.figure);
  const std::size_t beats = BeatsOf(skill, weapon).size();
  const int beat = static_cast<int>(std::min(cast.landed.size(), beats - 1));
  const bool all = EffectAt(skill.effect(), beat).all();
  Learn(cast, {}, figures);
  const auto& arts = Drawn(skill.look());
  cast.marks.resize(arts.size());
  for (int index = 0; index < arts.size(); ++index) {
    const skills::Fx& fx = arts[index];
    std::optional<std::vector<Mark>>& marks = cast.marks[index];
    if (marks) {
      for (Mark& mark : *marks) {
        if (Follows(fx.kind())) {
          mark.at = cast.known[mark.who].at;
        }
      }
      continue;
    }
    if (cast.clock < Seconds(fx.from_ms())) {
      continue;
    }
    marks.emplace();
    if (fx.at() != skills::Fx::EACH &&
        (fx.at() != skills::Fx::TARGET || !all)) {
      continue;
    }
    std::set<uint64_t> struck;
    const auto add = [&struck](const auto& ids, bool monster) {
      for (const uint32_t id : ids) {
        struck.insert(Who({.id = id, .monster = monster}));
      }
    };
    add(StruckBy(skill, weapon, cast.figure, figures, beat), true);
    add(RivalsStruckBy(skill, weapon, cast.figure, figures, beat, battle_),
        false);
    if (cast.landed.size() == beats) {
      add(cast.struck, true);
      add(cast.rivals, false);
    }
    Learn(cast, struck, figures);
    for (const auto& [who, mark] : cast.known) {
      // The parts of one picture, such as a letter and the hole in it, stay
      // together when a monster steps out of reach.
      if (fx.at() == skills::Fx::EACH || struck.contains(who)) {
        marks->push_back(mark);
      }
    }
    std::ranges::sort(*marks, {}, [&](const Mark& mark) {
      return Vector3Distance(mark.at, cast.figure.position);
    });
    if (marks->size() > most) {
      marks->resize(most);
    }
  }
}

void Fx::Behold(Cast& cast, const std::vector<Figure>& figures) const {
  if (!around_.mark) {
    return;
  }
  std::vector<Stature> bodies;
  for (const Figure& other : figures) {
    if (Picked(other, cast.figure.target, cast.figure.target_player) ||
        (other.monster && cast.struck.contains(other.id)) ||
        cast.known.contains(Who(other))) {
      bodies.push_back(around_.mark(other));
    }
  }
  if (!bodies.empty()) {
    cast.bodies = std::move(bodies);
  }
}

const Stature* Fx::StatureOf(const Cast& cast, float seconds) {
  if (cast.perches.size() < 2) {
    return nullptr;
  }
  std::size_t here = 0;
  while (here + 2 < cast.perches.size() &&
         cast.perches[here + 1].at <= seconds) {
    ++here;
  }
  return &cast.perches[here].mark;
}

std::optional<Vector3> Fx::TargetOf(const Cast& cast,
                                    const skills::Fx& fx) const {
  const Stature* mark = StatureOf(cast, Seconds(fx.from_ms()));
  return cast.target && mark != nullptr &&
                 SkillOf(cast.figure.to_skill)->effect().hops()
             ? std::optional(mark->at)
             : cast.target;
}

const items::Weapon* Fx::WeaponOf(const Figure& figure) const {
  const auto weapon = weapons_.find(figure.weapon);
  return weapon != weapons_.end() ? &weapon->second : nullptr;
}

float Fx::Lag(const Cast& cast) const {
  const skills::Skill& skill = *SkillOf(cast.figure.to_skill);
  const float still = static_cast<float>(skill.look().stop_ms()) / 1000.0f;
  if (still <= 0.0f) {
    return 0.0f;
  }
  const std::vector<Beat> blows = BeatsOf(skill, WeaponOf(cast.figure));
  float lag = 0.0f;
  for (std::size_t i = 0; i < cast.landed.size(); ++i) {
    const float since = cast.clock - blows[i].at;
    const float held = still * blows[i].weight;
    if (!cast.landed[i] || since < 0.0f) {
      continue;
    }
    const float most = (1.0f - kStill) * held;
    if (since < held) {
      lag += (1.0f - kStill) * since;
    } else if (since < held * (1.0f + kCatchUp)) {
      lag += most * (1.0f - (since - held) / (held * kCatchUp));
    }
  }
  return lag;
}

std::optional<Color> Fx::ElementOf(uint32_t id,
                                   const skills::Skill& skill) const {
  // A designed skill's id holds its element's in its second byte.
  const uint32_t element =
      IsDesigned(id) ? (id >> 8) & 0xFFu : skill.look().element();
  const auto found = elements_.find(element);
  if (found == elements_.end()) {
    return std::nullopt;
  }
  return found->second;
}

void Fx::Hold(std::vector<Figure>& figures) const {
  for (Figure& figure : figures) {
    float lag = 0.0f;
    if (const auto own = casts_.find(figure.id);
        !figure.monster && own != casts_.end() &&
        figure.to == protocol::MOTION_SKILL) {
      lag = own->second.clock - own->second.time;
    } else if (!figure.npc) {
      for (const auto& [id, cast] : casts_) {
        if ((figure.monster ? cast.struck : cast.rivals).contains(figure.id)) {
          lag = std::max(lag, cast.clock - cast.time);
        }
      }
    }
    figure.from_time = std::max(figure.from_time - lag, 0.0f);
    figure.to_time = std::max(figure.to_time - lag, 0.0f);
    if (const auto cast = casts_.find(figure.id);
        cast != casts_.end() && !figure.monster && !figure.npc &&
        figure.to == protocol::MOTION_SKILL &&
        figure.to_skill == cast->second.figure.to_skill) {
      figure.flit = cast->second.At(cast->second.time);
    }
  }
}

namespace {

bool Using(const Figure& angler, uint32_t skill) {
  return angler.to == protocol::MOTION_SKILL && angler.to_skill == skill;
}

Vector3 FloatOf(const Figure& angler, uint32_t bite) {
  const float dip =
      Using(angler, bite)
          ? 0.2f * std::sin(PI * std::clamp(angler.to_time / 0.6f, 0.0f, 1.0f))
          : 0.0f;
  const Vector3 line = angler.fishing.value_or(angler.position);
  return {line.x,
          Terrain::kSeaLevel + 0.03f * std::sin(2.5f * angler.to_time) - dip,
          line.z};
}

void AddFishingLine(const Figure& angler, Vector3 bob,
                    const Characters& characters, Canvas& canvas) {
  constexpr int kSteps = 16;
  constexpr Color kLine{0xDD, 0xE3, 0xE6, 0xD0};
  const auto blade = characters.Blade(angler);
  const Vector3 tip =
      blade ? blade->second
            : Vector3{angler.position.x + 0.5f * std::sin(angler.yaw),
                      angler.position.y + 1.5f,
                      angler.position.z + 0.5f * std::cos(angler.yaw)};
  const Vector3 end = Vector3Add(bob, {0.0f, 0.13f, 0.0f});
  const float sag = angler.to == protocol::MOTION_SKILL
                        ? 0.0f
                        : 0.05f * Vector3Distance(tip, end);
  std::array<Strokes::Rib, kSteps + 1> ribs;
  for (int i = 0; i <= kSteps; ++i) {
    const float t = static_cast<float>(i) / kSteps;
    const Vector3 at = Vector3Subtract(
        Vector3Lerp(tip, end, t), {0.0f, sag * 4.0f * t * (1.0f - t), 0.0f});
    // As thin as a line is from here, without going out from afar.
    const float thick = 0.0007f * Vector3Distance(at, canvas.eye);
    const Vector3 side = Vector3Normalize(Vector3CrossProduct(
        Vector3Subtract(end, tip), Vector3Subtract(canvas.eye, at)));
    ribs[i] = {.at = at, .side = Vector3Scale(side, thick), .color = kLine};
  }
  canvas.strokes.Use({.style = Strokes::Style::kGlow, .bright = 1.0f});
  canvas.strokes.Strip(ribs);
}

}  // namespace

void Fx::AddPerchGhosts(const Cast& cast, const skills::Fx& fx,
                        const Characters& characters) const {
  const float life = std::max(Seconds(fx.stay_ms()), 0.01f);
  const Color color =
      fx.color() != 0 ? GetColor(fx.color()) : cast.figure.color;
  for (std::size_t i = 0; i < cast.perches.size(); ++i) {
    // The first is at the place that it sets off from.
    const float left = cast.perches[i].at;
    const float age = cast.time - left;
    if (age < 0.0f || age > life) {
      continue;
    }
    Figure ghost = cast.figure;
    ghost.blend = 1.0f;
    ghost.to_time = std::max(left - 0.001f, 0.0f);
    if (i > 0) {
      ghost.flit = cast.perches[i - 1].place;
    }
    const float fade = 1.0f - age / life;
    characters.DrawGhost(
        ghost, Fade(color, 0.5f * fade * static_cast<float>(color.a) / 255.0f),
        ghosts_);
  }
}

void Fx::DrawGhosts(const Characters& characters, Shader shader) const {
  ghosts_.Clear();
  for (const auto& [id, cast] : casts_) {
    const skills::Skill& skill = *SkillOf(cast.figure.to_skill);
    for (const skills::Fx& fx : Drawn(skill.look())) {
      const float from = Seconds(fx.from_ms());
      const float span = Seconds(fx.for_ms());
      if (fx.kind() == skills::Fx::GHOSTS && !cast.perches.empty()) {
        AddPerchGhosts(cast, fx, characters);
        continue;
      }
      if (fx.kind() != skills::Fx::GHOSTS || cast.time < from ||
          cast.time > from + span + kGhostGap * fx.count()) {
        continue;
      }
      const Color color = GetColor(fx.color());
      for (int k = static_cast<int>(fx.count()); k >= 1; --k) {
        const float then = cast.time - kGhostGap * static_cast<float>(k);
        if (then < from || then > from + span) {
          continue;
        }
        Figure ghost = cast.figure;
        ghost.to_time = then;
        ghost.blend = 1.0f;
        for (std::size_t i = 1; i < cast.path.size(); ++i) {
          const auto& [t0, p0] = cast.path[i - 1];
          const auto& [t1, p1] = cast.path[i];
          if (then <= t1) {
            ghost.position = Vector3Lerp(
                p0, p1,
                t1 > t0 ? std::clamp((then - t0) / (t1 - t0), 0.0f, 1.0f)
                        : 1.0f);
            break;
          }
        }
        const float fade =
            1.0f - static_cast<float>(k) / static_cast<float>(fx.count() + 1);
        characters.DrawGhost(
            ghost,
            Fade(color, 0.45f * fade * static_cast<float>(color.a) / 255.0f),
            ghosts_);
      }
    }
  }
  if (ghosts_.empty()) {
    return;
  }
  ghosts_.Send(Instances::Order::kAsAdded);
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  ghosts_.Draw(shader);
  EndBlendMode();
  rlEnableDepthMask();
}

void Fx::Follow(Cast& cast, const skills::Look& look,
                const Characters& characters) {
  constexpr float kStep = 1.0f / 120.0f;
  // A stroke is laid out whole as it starts.
  float until = cast.time;
  for (const skills::Fx& fx : look.art()) {
    if (fx.kind() == skills::Fx::BRUSH && Seconds(fx.from_ms()) <= cast.time) {
      until = std::max(until, Seconds(fx.from_ms() + fx.for_ms()));
    }
  }
  Figure posed = cast.figure;
  posed.blend = 1.0f;
  // One that's still on the back starts from when it's in the hand.
  const float drawing = std::exchange(posed.stows[0].share, 0.0f) * Stow::kDraw;
  float at = drawing > 0.0f ? cast.time + drawing : 0.0f;
  if (!cast.blade.empty()) {
    at = cast.blade.back().at + kStep;
  }
  while (at <= until) {
    posed.to_time = at;
    posed.flit = cast.At(at);
    const auto blade = characters.Blade(posed);
    if (!blade) {
      return;
    }
    Vector3 shoulders = ShouldersAt(
        posed.flit.value_or(Flit{.at = posed.position, .yaw = posed.yaw}));
    if (IsMade(posed.to_skill)) {
      shoulders.y += BendAt(look.move(), 1000.0f * at).shift.y;
    }
    cast.blade.push_back({.at = at,
                          .hilt = blade->first,
                          .tip = blade->second,
                          .shoulders = shoulders});
    at += kStep;
  }
}

std::optional<Vector3> Fx::PlaceOf(const Cast& cast, const skills::Fx& fx,
                                   const Terrain& terrain) const {
  Vector3 at = cast.figure.position;
  float high = 0.0f;
  switch (fx.at()) {
    case skills::Fx::TARGET: {
      const std::optional<Vector3> target = TargetOf(cast, fx);
      if (!target) {
        return std::nullopt;
      }
      at = *target;
      high = cast.risen;
      if (const Stature* mark = StatureOf(cast, Seconds(fx.from_ms()))) {
        high += fx.high() * mark->height;
      }
      break;
    }
    case skills::Fx::HARVEST:
      if (!cast.harvested) {
        return std::nullopt;
      }
      at = cast.harvested->at;
      break;
    case skills::Fx::BLADE: {
      const auto now = std::ranges::find_if(
          cast.blade.rbegin(), cast.blade.rend(),
          [&](const BladeAt& blade) { return blade.at <= cast.time; });
      return now != cast.blade.rend() ? std::optional(now->tip) : std::nullopt;
    }
    case skills::Fx::FLOAT:
      if (!cast.figure.fishing) {
        return std::nullopt;
      }
      at = *cast.figure.fishing;
      at.y = std::max(terrain.Height(at.x, at.z), Terrain::kSeaLevel) + fx.up();
      return at;
    default:
      break;
  }
  const Vector3 ahead = AheadOf(cast.figure.yaw);
  at.x += fx.ahead() * ahead.x;
  at.z += fx.ahead() * ahead.z;
  at.y = terrain.HeightUnder(at.x, at.y, at.z) + fx.up() + high;
  return at;
}

std::span<const Fx::Mark> Fx::MarksOf(const Cast& cast, int index) {
  if (std::cmp_less(index, cast.marks.size())) {
    if (const std::optional<std::vector<Mark>>& marks = cast.marks[index]) {
      return *marks;
    }
  }
  return {};
}

std::vector<Fx::ArtPlace> Fx::FeetOf(const Cast& cast, int index) const {
  const skills::Fx& fx = Drawn(SkillOf(cast.figure.to_skill)->look())[index];
  std::vector<ArtPlace> places;
  for (const Mark& mark : MarksOf(cast, index)) {
    places.push_back(
        {.at = mark.at,
         .size = fx.size() * mark.scale * Shrunk(fx.kind(), mark.room),
         .marked = true});
  }
  if (!places.empty()) {
    return places;
  }
  const std::optional<Vector3> at =
      fx.at() == skills::Fx::TARGET ? TargetOf(cast, fx) : cast.figure.position;
  if (at) {
    places.push_back({.at = *at, .size = fx.size()});
  }
  return places;
}

std::vector<Fx::ArtPlace> Fx::PlacesOf(const Cast& cast, int index,
                                       const Terrain& terrain) const {
  const skills::Fx& fx = Drawn(SkillOf(cast.figure.to_skill)->look())[index];
  std::vector<ArtPlace> places = FeetOf(cast, index);
  if (const std::span<const Mark> marks = MarksOf(cast, index);
      !marks.empty()) {
    for (std::size_t i = 0; i < places.size(); ++i) {
      const Mark& mark = marks[i];
      Vector3& at = places[i].at;
      at.y = terrain.HeightUnder(at.x, at.y, at.z) + fx.up() * mark.scale +
             fx.high() * mark.height;
    }
    return places;
  }
  const std::optional<Vector3> at = PlaceOf(cast, fx, terrain);
  if (!at) {
    return {};
  }
  return {{.at = *at, .size = fx.size()}};
}

Color Fx::OwnColor(const Cast& cast, const skills::Fx& fx) {
  return fx.at() == skills::Fx::HARVEST && cast.harvested
             ? cast.harvested->color
             : cast.figure.color;
}

// A thin thread of wind off the weapon's tip, or of its element.
void Fx::AddRibbon(const Cast& cast, Canvas& canvas) const {
  std::vector<Vector3> tips;
  float fastest = 0.0f;
  float from = cast.time - kRibbon;
  // It doesn't follow a flash from one spot to the next.
  for (const Perch& perch : cast.perches) {
    if (perch.at <= cast.time) {
      from = std::max(from, perch.at + kArrives);
    }
  }
  for (const BladeAt& blade : cast.blade) {
    if (blade.at < from || blade.at > cast.time) {
      continue;
    }
    if (!tips.empty()) {
      fastest = std::max(fastest, Vector3Distance(tips.back(), blade.tip));
    }
    tips.push_back(blade.tip);
  }
  if (tips.size() < 3) {
    return;
  }
  // In m/s, from where it starts to show to in full.
  constexpr float kSlow = 5.0f;
  constexpr float kFast = 12.0f;
  const float quick =
      std::clamp((120.0f * fastest - kSlow) / (kFast - kSlow), 0.0f, 1.0f);
  const std::optional<Color> element =
      ElementOf(cast.figure.to_skill, *SkillOf(cast.figure.to_skill));
  PaintLine(
      canvas, tips,
      {.style = element ? Strokes::Style::kFlame : Strokes::Style::kWind,
       .wide = element ? 0.17f : 0.1f,
       .color = element.value_or(ColorLerp(cast.figure.color, WHITE, 0.35f)),
       .bright = element ? 1.2f : 1.0f,
       .cover = element ? 0.9f : 0.5f,
       .seed = 0.3f,
       .swell = 0.75f,
       .left = (element ? 0.7f : 0.5f) * quick,
       .flow = -3.0f * cast.time});
}

void Fx::Gather(const Scene& scene, const Camera3D& camera) {
  strokes_.Clear();
  pieces_.Clear();
  billows_.Clear();
  const float daylight = std::clamp(
      scene.atmosphere.sunlight[1] + 0.5f * scene.atmosphere.ambient[1], 0.0f,
      1.0f);
  shine_ = std::lerp(1.6f, 0.7f, daylight);
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const auto canvas_at = [&](Vector3 at) {
    return Canvas{.strokes = strokes_,
                  .pieces = pieces_,
                  .billows = billows_,
                  .terrain = *scene.grounds.At(at.x, at.z),
                  .eye = camera.position,
                  .right = right,
                  .up = Vector3CrossProduct(right, forward),
                  .forward = forward,
                  .wind = scene.wind,
                  .daylight = daylight,
                  .look = scene.look(at)};
  };
  constexpr float kFew = 4.0f;
  constexpr float kMany = 24.0f;
  const Frame frame{
      .characters = scene.characters,
      .target = camera.target,
      .sight = {.eye = camera.position, .forward = forward},
      .canvas_at = canvas_at,
      .busy = std::clamp(
          (static_cast<float>(casts_.size()) - kFew) / (kMany - kFew), 0.0f,
          1.0f)};
  DrawFishing(frame);
  DrawLoose(frame);
  streaks_.Draw(canvas_at);
  for (auto& [id, cast] : casts_) {
    DrawCast(cast, frame);
  }
  pieces_.Send(camera.position);
  billows_.Send(camera.position);
}

void Fx::DrawFishing(const Frame& frame) {
  for (const Figure& angler : anglers_) {
    if (Using(angler, casting_)) {
      continue;
    }
    const Vector3 bob = FloatOf(angler, biting_);
    Canvas canvas = frame.canvas_at(bob);
    AddFishingLine(angler, bob, frame.characters, canvas);
    const auto ball = [&](Vector3 at, Vector3 size, Color color) {
      pieces_.Add(Pieces::Shape::kGem, Laid(at, {0.0f, 0.0f, 1.0f}, kUp, size),
                  color, color);
    };
    ball(bob, {0.12f, 0.16f, 0.12f}, GetColor(0xD83A2EFF));
    ball(Vector3Add(bob, {0.0f, 0.085f, 0.0f}), {0.07f, 0.09f, 0.07f},
         RAYWHITE);
  }
}

void Fx::DrawLoose(const Frame& frame) const {
  for (const Loose& loose : loose_) {
    // Meters.
    constexpr float kFar = 90.0f;
    if (loose.age < 0.0f || Vector3Distance(loose.at, frame.target) > kFar) {
      continue;
    }
    Canvas canvas = frame.canvas_at(loose.at);
    DrawArt({.fx = loose.art,
             .at = PlaceOf(loose),
             .feet = loose.at,
             .now = loose.age,
             .age = loose.age,
             .span = Seconds(loose.art.for_ms()),
             .stay = Seconds(loose.art.stay_ms()),
             .seed = loose.seed},
            canvas);
  }
}

Fx::Share Fx::ShareOf(const Cast& cast, float away, float busy) {
  // In meters.
  constexpr float kNear = 18.0f;
  if (cast.figure.you) {
    return {};
  }
  const float off = std::clamp((away - kNear) / (kSeen - kNear), 0.0f, 1.0f);
  return {.many = std::lerp(1.0f, 0.4f, busy) * std::lerp(1.0f, 0.25f, off),
          .calm = std::lerp(1.0f, 0.75f, busy)};
}

void Fx::DrawCast(Cast& cast, const Frame& frame) {
  const float away = Vector3Distance(cast.figure.position, frame.target);
  if (away > 1.5f * kSeen) {
    return;
  }
  const skills::Skill& skill = *SkillOf(cast.figure.to_skill);
  Follow(cast, skill.look(), frame.characters);
  Canvas canvas = frame.canvas_at(cast.figure.position);
  const std::optional<Flit> stands = cast.At(cast.time);
  const std::optional<HiddenDepths> cover = CoverOf(
      frame.sight, stands ? stands->at : cast.figure.position, cast.bodies);
  const Share share = ShareOf(cast, away, frame.busy);
  if (DrawArts(cast, skill, share, cover, frame.sight, canvas)) {
    return;
  }
  const Strokes::Mark since = strokes_.mark();
  AddRibbon(cast, canvas);
  if (cover) {
    strokes_.BringForward(since, frame.sight, *cover,
                          cast.figure.position.y + kOverGround);
  }
}

bool Fx::DrawArts(const Cast& cast, const skills::Skill& skill, Share share,
                  const std::optional<HiddenDepths>& cover,
                  const Viewpoint& sight, Canvas& canvas) {
  std::vector<float> blows;
  for (const Beat& beat : BeatsOf(skill, WeaponOf(cast.figure))) {
    blows.push_back(beat.at);
  }
  bool brushed = false;
  const auto& arts = Drawn(skill.look());
  for (int index = 0; index < arts.size(); ++index) {
    const skills::Fx& fx = arts[index];
    const bool held =
        fx.kind() == skills::Fx::BRUSH || fx.at() == skills::Fx::BLADE;
    const float now = held ? cast.time : cast.clock;
    const float age = now - Seconds(fx.from_ms());
    if (age < 0.0f || age > Seconds(fx.for_ms() + fx.stay_ms())) {
      continue;
    }
    const std::vector<ArtPlace> places = PlacesOf(cast, index, canvas.terrain);
    brushed = brushed || (fx.kind() == skills::Fx::BRUSH && !places.empty());
    // Fewer pieces at each of several.
    const float each =
        1.0f / (1.0f + 0.12f * (static_cast<float>(places.size()) - 1.0f));
    skills::Fx sized = fx;
    uint32_t which = 0;
    for (const ArtPlace& place : places) {
      const Vector3& at = place.at;
      sized.set_size(place.size);
      const Strokes::Mark since = strokes_.mark();
      DrawArt({.fx = sized,
               .at = at,
               .feet = OnGround(canvas.terrain, cast.figure.position,
                                {0.0f, 0.0f}, 0.0f),
               .marked = place.marked,
               .yaw = cast.figure.yaw,
               .now = now,
               .age = age,
               .span = Seconds(fx.for_ms()),
               .stay = Seconds(fx.stay_ms()),
               .seed = cast.seed + 7919u * which++,
               .index = static_cast<uint32_t>(index),
               .own = OwnColor(cast, fx),
               .arc = skill.effect().arc(),
               .blows = blows,
               .blade = cast.blade,
               .perches = cast.perches,
               .many = each * share.many,
               .calm = share.calm},
              canvas);
      if (cover && StandsBefore(fx.kind())) {
        strokes_.BringForward(
            since, sight, *cover,
            canvas.terrain.HeightUnder(at.x, at.y, at.z) + kOverGround);
      }
    }
  }
  return brushed;
}

void Fx::set_light(const Atmosphere& atmosphere) {
  const StyleLight lights = LightOf(atmosphere);
  for (const Shader& shader : billows_.shaders()) {
    SetShaderValue(shader, GetShaderLocation(shader, "styleLight"),
                   lights.light.data(), SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "styleShade"),
                   lights.shade.data(), SHADER_UNIFORM_VEC3);
  }
}

void Fx::DrawSolid(Billows::Pass pass) const {
  pieces_.Draw(pass == Billows::Pass::kFrame);
  billows_.Draw(pass);
}

void Fx::DrawLight(const Atmosphere& atmosphere) {
  strokes_.Draw(atmosphere, static_cast<float>(rlGetFramebufferHeight()));
}

void Fx::DrawBends(unsigned int framebuffer) {
  if (framebuffer != 0 && strokes_.bends()) {
    strokes_.DrawBends(framebuffer);
  }
}

void Fx::Press(std::vector<Foot>& feet) const {
  for (const auto& [id, cast] : casts_) {
    const skills::Look& look = SkillOf(cast.figure.to_skill)->look();
    for (int index = 0; index < look.art_size(); ++index) {
      const skills::Fx& fx = look.art(index);
      const float age = cast.clock - Seconds(fx.from_ms());
      const float life = Seconds(fx.for_ms() + fx.stay_ms());
      if (age < 0.0f || age > life || life <= 0.0f) {
        continue;
      }
      const bool gusts =
          fx.kind() == skills::Fx::FIREBALL || fx.kind() == skills::Fx::GEODE;
      for (const ArtPlace& place : FeetOf(cast, index)) {
        const float ahead = gusts && !place.marked ? fx.ahead() : 0.0f;
        const Vector3 at =
            Vector3Add(place.at, Vector3Scale(AheadOf(cast.figure.yaw), ahead));
        if (const auto foot = FootOf(fx, at, place.size, age)) {
          feet.push_back(*foot);
        }
      }
    }
  }
}

void Fx::Lights(const Camera3D& camera, const Grounds& grounds,
                std::vector<PointLight>& lights) const {
  // A fight's worth of them would light the ground like a stage.
  constexpr std::size_t kMost = 4;
  std::vector<std::pair<float, PointLight>> found;
  const auto add = [&](const skills::Fx& fx, float age, Color color,
                       const ArtPlace& place, bool yours) {
    const float span = Seconds(fx.for_ms());
    const float stay = Seconds(fx.stay_ms());
    if (fx.kind() != skills::Fx::LIGHT || age < 0.0f || age > span + stay) {
      return;
    }
    const float left =
        age < span ? age / span : std::pow(1.0f - (age - span) / stay, 2.0f);
    const float bright = shine_ * left * static_cast<float>(color.a) / 255.0f *
                         static_cast<float>(std::max(fx.count(), 1u));
    const auto channel = [bright](unsigned char c) {
      return bright * static_cast<float>(c) / 255.0f;
    };
    const float away = Vector3Distance(place.at, camera.target);
    found.emplace_back((yours ? 4.0f : 1.0f) * bright / (4.0f + away),
                       PointLight{.at = place.at,
                                  .color = {channel(color.r), channel(color.g),
                                            channel(color.b)},
                                  .reach = place.size});
  };
  for (const Loose& loose : loose_) {
    add(loose.art, loose.age, GetColor(loose.art.color()),
        {.at = PlaceOf(loose), .size = loose.art.size()}, loose.yours);
  }
  for (const auto& [id, cast] : casts_) {
    const Vector3& feet = cast.figure.position;
    const Terrain& terrain = *grounds.At(feet.x, feet.z);
    const skills::Look& look = SkillOf(cast.figure.to_skill)->look();
    for (int index = 0; index < look.art_size(); ++index) {
      const skills::Fx& fx = look.art(index);
      if (fx.kind() != skills::Fx::LIGHT) {
        continue;
      }
      const Color color =
          fx.color() != 0 ? GetColor(fx.color()) : OwnColor(cast, fx);
      for (const ArtPlace& place : PlacesOf(cast, index, terrain)) {
        add(fx, cast.clock - Seconds(fx.from_ms()), color, place,
            cast.figure.you);
      }
    }
  }
  std::ranges::sort(found, std::ranges::greater{},
                    [](const auto& light) { return light.first; });
  for (std::size_t i = 0; i < std::min(found.size(), kMost); ++i) {
    lights.push_back(found[i].second);
  }
}

Vector3 Fx::Shake() const {
  // Meters per `size`, which also sets how heavy the blow sounds.
  constexpr float kMeters = 0.2f;
  float strongest = 0.0f;
  float at = 0.0f;
  for (const auto& [id, cast] : casts_) {
    if (!cast.figure.you) {
      continue;
    }
    for (const skills::Fx& fx : SkillOf(cast.figure.to_skill)->look().fx()) {
      const float age = cast.clock - static_cast<float>(fx.from_ms()) / 1000.0f;
      const float span = static_cast<float>(fx.for_ms()) / 1000.0f;
      if (fx.kind() != skills::Fx::SHAKE || age < 0.0f || age > span) {
        continue;
      }
      const float size =
          kMeters * fx.size() * std::pow(1.0f - age / span, 2.0f);
      if (size > strongest) {
        strongest = size;
        at = age;
      }
    }
  }
  return {strongest * std::sin(at * 71.0f),
          0.6f * strongest * std::sin(at * 53.0f + 1.3f),
          strongest * std::sin(at * 67.0f + 2.1f)};
}

std::optional<Fx::Impact> Fx::Flash() const {
  for (const auto& [id, cast] : casts_) {
    if (!cast.figure.you) {
      continue;
    }
    for (const skills::Fx& fx : SkillOf(cast.figure.to_skill)->look().art()) {
      const float age = cast.clock - Seconds(fx.from_ms());
      if (fx.kind() == skills::Fx::FLASH && age >= 0.0f &&
          age < Seconds(fx.for_ms())) {
        return Impact{
            .light = GetColor(fx.color()),
            .dark = fx.shades_size() > 0 ? GetColor(fx.shades(0)) : BLACK};
      }
    }
  }
  return std::nullopt;
}

float Fx::Zoom() const {
  constexpr float kIn = 0.25f;
  constexpr float kOut = 0.35f;
  float zoom = 0.0f;
  for (const auto& [id, cast] : casts_) {
    if (!cast.figure.you) {
      continue;
    }
    for (const skills::Fx& fx : SkillOf(cast.figure.to_skill)->look().fx()) {
      const float span = static_cast<float>(fx.for_ms()) / 1000.0f;
      const float u =
          (cast.clock - static_cast<float>(fx.from_ms()) / 1000.0f) / span;
      if (fx.kind() != skills::Fx::ZOOM || u < 0.0f || u > 1.0f) {
        continue;
      }
      auto smooth = [](float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
      };
      zoom += fx.size() * smooth(u / kIn) * smooth((1.0f - u) / kOut);
    }
  }
  return zoom;
}

}  // namespace nanommo
