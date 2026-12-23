#include "client/figures/fx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>
#include "google/protobuf/repeated_ptr_field.h"

#include "client/figures/arts.h"
#include "client/render/picking.h"
#include "client/render/scene.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};

// Of Leap::impact, for dust.
constexpr float kHard = 0.4f;

float Seconds(uint32_t ms) { return static_cast<float>(ms) / 1000.0f; }

// `fx` is only drawn where a look has no art, as the splash of fishing.
const google::protobuf::RepeatedPtrField<skills::Fx>& Drawn(
    const skills::Look& look) {
  return look.art().empty() ? look.fx() : look.art();
}

}  // namespace

Fx::Fx(const SkillTable& skills, const ItemTable& items, skills::Fx dust)
    : skills_(skills.by_id), dust_(std::move(dust)), streaks_(items) {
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
  for (const auto& [id, skill] : skills_) {
    float end = 0.0f;
    for (const auto* list : {&skill.look().fx(), &skill.look().art()}) {
      for (const skills::Fx& fx : *list) {
        end = std::max(end, Seconds(fx.from_ms() + fx.for_ms() + fx.stay_ms()));
      }
    }
    if (!skill.look().move().keys().empty()) {
      end = std::max(end, static_cast<float>(
                              skill.look().move().keys().rbegin()->at_ms()) /
                                  1000.0f +
                              kRibbon);
    }
    ends_[id] = end;
  }
}

Fx::~Fx() = default;

void Fx::Update(const std::vector<Figure>& figures, float seconds) {
  anglers_.clear();
  for (const Figure& figure : figures) {
    if (figure.fishing && !figure.monster && !figure.npc) {
      anglers_.push_back(figure);
    }
  }
  for (Landing& landing : landings_) {
    landing.age += seconds;
  }
  std::erase_if(landings_, [this](const Landing& landing) {
    return landing.age > Seconds(dust_.for_ms() + dust_.stay_ms());
  });
  for (const Figure& figure : figures) {
    if (figure.leap.down <= 0.0f && figure.leap.impact > kHard &&
        figure.elevation <= 0.0f && figure.depth <= 0.0f && dust_.count() > 0) {
      landings_.push_back({.at = figure.position, .seed = ++seeds_});
    }
  }
  streaks_.Update(figures, seconds);
  for (auto& [id, cast] : casts_) {
    cast.clock += seconds;
  }
  for (const Figure& figure : figures) {
    const auto skill = skills_.find(figure.to_skill);
    if (figure.monster || figure.npc || figure.to != protocol::MOTION_SKILL ||
        skill == skills_.end()) {
      continue;
    }
    auto [found, fresh] = casts_.try_emplace(figure.id);
    Cast& cast = found->second;
    if (fresh || cast.figure.to_skill != figure.to_skill ||
        figure.to_time < cast.clock - seconds) {
      cast = Cast{.seed = ++seeds_};
    }
    cast.figure = figure;
    cast.clock = figure.to_time;
    // The fx still land where a killed monster fell, and a blast stays where
    // its first hit was.
    const bool settled =
        skill->second.effect().blast() > 0.0f && !cast.landed.empty();
    for (const Figure& other : figures) {
      if (!settled && Picked(other, figure.target, figure.target_player)) {
        cast.target = other.position;
      }
    }
  }
  for (auto& [id, cast] : casts_) {
    const skills::Skill& skill = skills_.at(cast.figure.to_skill);
    for (const skills::Fx& fx : skill.look().art()) {
      const float from = Seconds(fx.from_ms());
      const bool there = fx.at() != skills::Fx::TARGET || cast.target;
      if (fx.kind() == skills::Fx::SHOCK && there && from > cast.heard &&
          from <= cast.clock) {
        shocks_.push_back({.at = fx.at() == skills::Fx::TARGET
                                     ? *cast.target
                                     : cast.figure.position,
                           .reach = fx.size()});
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
          .struck = StruckBy(skill, weapon, cast.figure, figures)};
      if (StrikesRival(skill, weapon, cast.figure, figures)) {
        contact.struck_player = cast.figure.target_player;
      }
      cast.struck.insert(contact.struck.begin(), contact.struck.end());
      cast.landed.push_back(!contact.struck.empty());
      // Drops hits from before the figure came into view.
      constexpr float kLate = 0.15f;
      if (late < kLate) {
        contacts_.push_back(std::move(contact));
      }
    }
    cast.time = cast.clock - Lag(cast);
    cast.figure.to_time = cast.time;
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
    return cast.time > ends_.at(cast.figure.to_skill);
  });
}

const items::Weapon* Fx::WeaponOf(const Figure& figure) const {
  const auto weapon = weapons_.find(figure.weapon);
  return weapon != weapons_.end() ? &weapon->second : nullptr;
}

float Fx::Lag(const Cast& cast) const {
  const skills::Skill& skill = skills_.at(cast.figure.to_skill);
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
      (id & kDesigned) != 0 ? (id >> 8) & 0xFFu : skill.look().element();
  const auto found = elements_.find(element);
  if (found == elements_.end()) {
    return std::nullopt;
  }
  return found->second;
}

void Fx::Hold(std::vector<Figure>& figures) const {
  for (Figure& figure : figures) {
    float lag = 0.0f;
    if (figure.monster) {
      for (const auto& [id, cast] : casts_) {
        if (cast.struck.contains(figure.id)) {
          lag = std::max(lag, cast.clock - cast.time);
        }
      }
    } else if (const auto cast = casts_.find(figure.id);
               cast != casts_.end() && figure.to == protocol::MOTION_SKILL) {
      lag = cast->second.clock - cast->second.time;
    }
    figure.from_time = std::max(figure.from_time - lag, 0.0f);
    figure.to_time = std::max(figure.to_time - lag, 0.0f);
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

void Fx::DrawGhosts(const Characters& characters, Shader shader) const {
  ghosts_.Clear();
  for (const auto& [id, cast] : casts_) {
    const skills::Skill& skill = skills_.at(cast.figure.to_skill);
    for (const skills::Fx& fx : Drawn(skill.look())) {
      const float from = Seconds(fx.from_ms());
      const float span = Seconds(fx.for_ms());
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
  for (; at <= until; at += kStep) {
    posed.to_time = at;
    const auto blade = characters.Blade(posed);
    if (!blade) {
      return;
    }
    cast.blade.push_back({.at = at,
                          .hilt = blade->first,
                          .tip = blade->second,
                          .feet = cast.figure.position});
  }
}

std::optional<Vector3> Fx::PlaceOf(const Cast& cast, const skills::Fx& fx,
                                   const Terrain& terrain) const {
  Vector3 at = cast.figure.position;
  switch (fx.at()) {
    case skills::Fx::TARGET:
      if (!cast.target) {
        return std::nullopt;
      }
      at = *cast.target;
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
  at.y = terrain.HeightUnder(at.x, at.y, at.z) + fx.up();
  return at;
}

// A thin thread of wind off the weapon's tip, or of its element.
void Fx::AddRibbon(const Cast& cast, Canvas& canvas) const {
  std::vector<Vector3> tips;
  float fastest = 0.0f;
  for (const BladeAt& blade : cast.blade) {
    if (blade.at < cast.time - kRibbon || blade.at > cast.time) {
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
      ElementOf(cast.figure.to_skill, skills_.at(cast.figure.to_skill));
  PaintLine(
      canvas, tips,
      {.style = element ? Strokes::Style::kFlame : Strokes::Style::kWind,
       .wide = element ? 0.17f : 0.1f,
       .color = element.value_or(ColorLerp(ColorOf(cast.figure), WHITE, 0.35f)),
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
  Canvas canvas{.strokes = strokes_,
                .pieces = pieces_,
                .billows = billows_,
                .terrain = scene.terrain,
                .eye = camera.position,
                .right = {},
                .up = {},
                .forward = Vector3Normalize(
                    Vector3Subtract(camera.target, camera.position)),
                .wind = scene.wind,
                .daylight = daylight,
                .look = scene.look,
                .poses = poses_};
  canvas.right =
      Vector3Normalize(Vector3CrossProduct(canvas.forward, camera.up));
  canvas.up = Vector3CrossProduct(canvas.right, canvas.forward);
  for (const Figure& angler : anglers_) {
    if (Using(angler, casting_)) {
      continue;
    }
    const Vector3 bob = FloatOf(angler, biting_);
    AddFishingLine(angler, bob, scene.characters, canvas);
    const auto ball = [&](Vector3 at, Vector3 size, Color color) {
      pieces_.Add(Pieces::Shape::kGem, Laid(at, {0.0f, 0.0f, 1.0f}, kUp, size),
                  color, color);
    };
    ball(bob, {0.12f, 0.16f, 0.12f}, GetColor(0xD83A2EFF));
    ball(Vector3Add(bob, {0.0f, 0.085f, 0.0f}), {0.07f, 0.09f, 0.07f},
         RAYWHITE);
  }
  for (const Landing& landing : landings_) {
    DrawArt({.fx = dust_,
             .at = landing.at,
             .feet = landing.at,
             .age = landing.age,
             .span = Seconds(dust_.for_ms()),
             .stay = Seconds(dust_.stay_ms()),
             .seed = landing.seed},
            canvas);
  }
  streaks_.Draw(canvas);
  // In a crowd our own stands out, while everyone else's is told more briefly.
  constexpr float kFew = 4.0f;
  constexpr float kMany = 24.0f;
  const float busy = std::clamp(
      (static_cast<float>(casts_.size()) - kFew) / (kMany - kFew), 0.0f, 1.0f);
  for (auto& [id, cast] : casts_) {
    // In meters.
    constexpr float kNear = 18.0f;
    constexpr float kFar = 60.0f;
    const float away = Vector3Distance(cast.figure.position, camera.target);
    if (away > 1.5f * kFar) {
      continue;
    }
    const float off = std::clamp((away - kNear) / (kFar - kNear), 0.0f, 1.0f);
    const bool you = cast.figure.you;
    const float many =
        you ? 1.0f : std::lerp(1.0f, 0.4f, busy) * std::lerp(1.0f, 0.25f, off);
    const float calm = you ? 1.0f : std::lerp(1.0f, 0.75f, busy);
    const skills::Skill& skill = skills_.at(cast.figure.to_skill);
    Follow(cast, skill.look(), scene.characters);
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
      const std::optional<Vector3> at = PlaceOf(cast, fx, scene.terrain);
      if (!at) {
        continue;
      }
      brushed = brushed || fx.kind() == skills::Fx::BRUSH;
      DrawArt({.fx = fx,
               .at = *at,
               .feet = OnGround(scene.terrain, cast.figure.position,
                                {0.0f, 0.0f}, 0.0f),
               .yaw = cast.figure.yaw,
               .now = now,
               .age = age,
               .span = Seconds(fx.for_ms()),
               .stay = Seconds(fx.stay_ms()),
               .seed = cast.seed,
               .index = static_cast<uint32_t>(index),
               .own = ColorOf(cast.figure),
               .arc = skill.effect().arc(),
               .blows = blows,
               .blade = cast.blade,
               .many = many,
               .calm = calm},
              canvas);
    }
    if (!brushed) {
      AddRibbon(cast, canvas);
    }
  }
  pieces_.Send();
  billows_.Send(camera.position);
}

void Fx::set_light(const Style& style, const Atmosphere& atmosphere) {
  StyleLight lights = LightOf(style, atmosphere);
  if (style.surface == Style::Surface::kOwn) {
    constexpr std::array<float, 3> kDeep = {0.5f, 0.5f, 0.62f};
    for (std::size_t i = 0; i < kDeep.size(); ++i) {
      lights.shade[i] *= kDeep[i];
    }
  }
  for (const Shader& shader : billows_.shaders()) {
    SetShaderValue(shader, GetShaderLocation(shader, "styleLight"),
                   lights.light.data(), SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "styleShade"),
                   lights.shade.data(), SHADER_UNIFORM_VEC3);
  }
}

void Fx::DrawSolid(Billows::Pass pass) const {
  pieces_.Draw();
  billows_.Draw(pass);
}

void Fx::DrawLight(const Atmosphere& atmosphere, bool lined) {
  strokes_.Draw(atmosphere, static_cast<float>(rlGetFramebufferHeight()),
                lined);
}

void Fx::DrawBends(unsigned int framebuffer) {
  if (framebuffer != 0 && strokes_.bends()) {
    strokes_.DrawBends(framebuffer);
  }
}

void Fx::Press(std::vector<Foot>& feet) const {
  for (const auto& [id, cast] : casts_) {
    for (const skills::Fx& fx : skills_.at(cast.figure.to_skill).look().art()) {
      const float age = cast.clock - Seconds(fx.from_ms());
      const float span = Seconds(fx.for_ms());
      const float life = span + Seconds(fx.stay_ms());
      if (age < 0.0f || age > life || life <= 0.0f ||
          (fx.at() == skills::Fx::TARGET && !cast.target)) {
        continue;
      }
      const Vector3 middle =
          fx.at() == skills::Fx::TARGET ? *cast.target : cast.figure.position;
      const Vector2 at{middle.x, middle.z};
      switch (fx.kind()) {
        case skills::Fx::SHOCK: {
          const float front = fx.size() * EaseOut(std::min(age / span, 1.0f));
          feet.push_back({.at = at,
                          .radius = front + 0.2f,
                          .weight = 1.0f - age / life,
                          .inner = std::max(front - 1.0f, 0.0f)});
          break;
        }
        case skills::Fx::FRACTURE:
        case skills::Fx::SNOWFLAKE:
        case skills::Fx::ROOTS:
          // It's flat for as long as there's a pattern to see on the ground.
          feet.push_back(
              {.at = at,
               .radius = fx.size() * EaseOut(std::min(age / 0.12f, 1.0f)),
               .weight = std::min(3.0f * (1.0f - age / life), 1.0f)});
          break;
        case skills::Fx::FIREBALL:
        case skills::Fx::GEODE: {
          // The gust leans the grass outward and lets it stand up again.
          const Vector3 ahead = AheadOf(cast.figure.yaw);
          feet.push_back(
              {.at = {at.x + fx.ahead() * ahead.x, at.y + fx.ahead() * ahead.z},
               .radius = 1.4f * fx.size() * EaseOut(std::min(age / 0.1f, 1.0f)),
               .weight = 0.4f * std::exp(-2.5f * age)});
          break;
        }
        case skills::Fx::WHIRL:
          feet.push_back(
              {.at = at,
               .radius = 0.8f * fx.size(),
               .weight = 0.7f * std::min(3.0f * (1.0f - age / life), 1.0f)});
          break;
        default:
          break;
      }
    }
  }
}

void Fx::Lights(const Camera3D& camera, const Terrain& terrain,
                std::vector<PointLight>& lights) const {
  // A fight's worth of them would light the ground like a stage.
  constexpr std::size_t kMost = 4;
  std::vector<std::pair<float, PointLight>> found;
  for (const auto& [id, cast] : casts_) {
    for (const skills::Fx& fx : skills_.at(cast.figure.to_skill).look().art()) {
      const float age = cast.clock - Seconds(fx.from_ms());
      const float span = Seconds(fx.for_ms());
      const float stay = Seconds(fx.stay_ms());
      if (fx.kind() != skills::Fx::LIGHT || age < 0.0f || age > span + stay) {
        continue;
      }
      const std::optional<Vector3> at = PlaceOf(cast, fx, terrain);
      if (!at) {
        continue;
      }
      const float left =
          age < span ? age / span : std::pow(1.0f - (age - span) / stay, 2.0f);
      const Color color =
          fx.color() != 0 ? GetColor(fx.color()) : ColorOf(cast.figure);
      const float bright = shine_ * left * static_cast<float>(color.a) /
                           255.0f *
                           static_cast<float>(std::max(fx.count(), 1u));
      const auto channel = [bright](unsigned char c) {
        return bright * static_cast<float>(c) / 255.0f;
      };
      const float away = Vector3Distance(*at, camera.target);
      found.emplace_back(
          (cast.figure.you ? 4.0f : 1.0f) * bright / (4.0f + away),
          PointLight{
              .at = *at,
              .color = {channel(color.r), channel(color.g), channel(color.b)},
              .reach = fx.size()});
    }
  }
  std::ranges::sort(found, std::ranges::greater{},
                    [](const auto& light) { return light.first; });
  for (std::size_t i = 0; i < std::min(found.size(), kMost); ++i) {
    lights.push_back(found[i].second);
  }
}

Vector3 Fx::Shake(Vector3 camera) const {
  Vector3 shake{0.0f, 0.0f, 0.0f};
  for (const auto& [id, cast] : casts_) {
    for (const skills::Fx& fx : skills_.at(cast.figure.to_skill).look().fx()) {
      const float age = cast.clock - static_cast<float>(fx.from_ms()) / 1000.0f;
      const float span = static_cast<float>(fx.for_ms()) / 1000.0f;
      if (fx.kind() != skills::Fx::SHAKE || age < 0.0f || age > span) {
        continue;
      }
      const Vector3 from = fx.at() == skills::Fx::TARGET && cast.target
                               ? *cast.target
                               : cast.figure.position;
      const float near = std::clamp(
          1.0f - (Vector3Distance(camera, from) - 15.0f) / 25.0f, 0.0f, 1.0f);
      const float size = fx.size() * std::pow(1.0f - age / span, 2.0f) * near;
      shake =
          Vector3Add(shake, Vector3{size * std::sin(age * 71.0f),
                                    0.6f * size * std::sin(age * 53.0f + 1.3f),
                                    size * std::sin(age * 67.0f + 2.1f)});
    }
  }
  return shake;
}

std::optional<Fx::Impact> Fx::Flash() const {
  for (const auto& [id, cast] : casts_) {
    if (!cast.figure.you) {
      continue;
    }
    for (const skills::Fx& fx : skills_.at(cast.figure.to_skill).look().art()) {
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
    for (const skills::Fx& fx : skills_.at(cast.figure.to_skill).look().fx()) {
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
