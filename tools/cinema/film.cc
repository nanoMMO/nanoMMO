#include "tools/cinema/film.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"

#include "common/content/text.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"

namespace nanommo::cinema {
namespace {

// Seed of the server's first world. Lands add an offset to it.
constexpr uint32_t kWorldSeed = 1;
// Degrees, for keys without a fov.
constexpr float kFov = 45.0f;
// m/s, same as World.
constexpr float kWalkSpeed = 2.2f;
constexpr float kRunSpeed = 4.66f;
// Same as the server's.
constexpr float kGravity = 14.0f;

float Smooth(float s) { return s * s * (3.0f - 2.0f * s); }

// Blends from linear at ease 0 to smoothstep at 1.
float Eased(float s, float ease) {
  s = std::clamp(s, 0.0f, 1.0f);
  return s + ease * (Smooth(s) - s);
}

// Passes through b at u = 0 and c at u = 1.
Vector3 CatmullRom(Vector3 a, Vector3 b, Vector3 c, Vector3 d, float u) {
  const float u2 = u * u;
  const float u3 = u2 * u;
  const auto term = [&](float pa, float pb, float pc, float pd) {
    return 0.5f * (2.0f * pb + (pc - pa) * u +
                   (2.0f * pa - 5.0f * pb + 4.0f * pc - pd) * u2 +
                   (3.0f * pb - pa - 3.0f * pc + pd) * u3);
  };
  return {term(a.x, b.x, c.x, d.x), term(a.y, b.y, c.y, d.y),
          term(a.z, b.z, c.z, d.z)};
}

float Radians(float degrees) { return degrees * DEG2RAD; }

Camera3D Lens(Vector3 eye, Vector3 look, float fov) {
  return {.position = eye,
          .target = look,
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = fov,
          .projection = CAMERA_PERSPECTIVE};
}

Camera3D Along(const google::protobuf::RepeatedPtrField<Key>& keys,
               float seconds, float ease, const Terrain& terrain) {
  // Missing fields keep the previous key's value.
  std::vector<Vector3> eyes, looks;
  std::vector<float> fovs, times;
  for (const Key& key : keys) {
    eyes.push_back(Place(key.eye(), terrain));
    looks.push_back(key.has_look()  ? Place(key.look(), terrain)
                    : looks.empty() ? Vector3Add(eyes.back(), {0, 0, 1})
                                    : looks.back());
    fovs.push_back(key.fov() > 0.0f ? key.fov()
                   : fovs.empty()   ? kFov
                                    : fovs.back());
    times.push_back(key.at());
  }
  const int n = static_cast<int>(keys.size());
  if (n == 1) {
    return Lens(eyes[0], looks[0], fovs[0]);
  }
  // Ease over the whole path, not between keys.
  const float first = times.front();
  const float span = std::max(times.back() - first, 1e-3f);
  const float t = first + span * Eased((seconds - first) / span, ease);
  int i = 0;
  while (i < n - 2 && t > times[i + 1]) {
    ++i;
  }
  const float u = std::clamp(
      (t - times[i]) / std::max(times[i + 1] - times[i], 1e-3f), 0.0f, 1.0f);
  const auto curve = [&](const std::vector<Vector3>& p) {
    return CatmullRom(p[std::max(i - 1, 0)], p[i], p[i + 1],
                      p[std::min(i + 2, n - 1)], u);
  };
  return Lens(curve(eyes), curve(looks), Lerp(fovs[i], fovs[i + 1], u));
}

Camera3D Round(const Orbit& orbit, float share, const Terrain& terrain) {
  const Vector3 center = Place(orbit.center(), terrain);
  const float angle = Radians(Lerp(orbit.from(), orbit.to(), share));
  const Vector3 eye = {center.x + orbit.radius() * std::sin(angle),
                       center.y + orbit.up(),
                       center.z + orbit.radius() * std::cos(angle)};
  return Lens(eye, center, orbit.fov() > 0.0f ? orbit.fov() : kFov);
}

struct Spot {
  Vector2 at;
  float yaw = 0.0f;
  float up = 0.0f;
  protocol::Motion motion = protocol::MOTION_IDLE;
};

Spot Walked(const Point& start, float yaw,
            const google::protobuf::RepeatedPtrField<Leg>& legs, float game) {
  Spot spot{.at = {start.x(), start.z()}, .yaw = yaw, .up = start.up()};
  // Arrival time of the previous leg.
  float free = -1e9f;
  for (const Leg& leg : legs) {
    const float off = std::max(leg.at(), free);
    if (game < off) {
      break;
    }
    const Vector2 to = {leg.to().x(), leg.to().z()};
    const Vector2 way = Vector2Subtract(to, spot.at);
    const float along = Vector2Length(way);
    const float distance = std::hypot(along, leg.to().up() - spot.up);
    const float speed = leg.speed() > 0.0f ? leg.speed()
                        : leg.run()        ? kRunSpeed
                                           : kWalkSpeed;
    const float arrive = off + distance / speed;
    if (along > 1e-3f) {
      spot.yaw = std::atan2(way.x, way.y);
    }
    if (game < arrive) {
      const float share = (game - off) / (arrive - off);
      spot.at = Vector2Lerp(spot.at, to, share);
      spot.up = std::lerp(spot.up, leg.to().up(), share);
      spot.motion = leg.run() ? protocol::MOTION_RUN : protocol::MOTION_WALK;
      return spot;
    }
    spot.at = to;
    spot.up = leg.to().up();
    free = arrive;
  }
  return spot;
}

Spot Dashed(const Player& player, const DashRules& rules, float game) {
  const float yaw = Radians(player.yaw());
  Spot spot = Walked(player.at(), yaw, player.legs(), game);
  for (const Dash& dash : player.dashes()) {
    if (game < dash.at()) {
      continue;
    }
    const float along =
        dash.has_yaw() ? Radians(dash.yaw())
                       : Walked(player.at(), yaw, player.legs(), dash.at()).yaw;
    const float left = std::max(1.0f - (game - dash.at()) / rules.lasts, 0.0f);
    const float way = rules.distance * (1.0f - left * left);
    spot.at.x += way * std::sin(along);
    spot.at.y += way * std::cos(along);
    spot.yaw = left > 0.0f ? along : spot.yaw;
  }
  return spot;
}

}  // namespace

absl::StatusOr<Film> ReadFilm(const std::string& path) {
  absl::StatusOr<std::string> text = ReadFile(path);
  if (!text.ok()) {
    return text.status();
  }
  Film film;
  if (absl::Status parsed = ParseText(*text, film); !parsed.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ": ", parsed.message()));
  }
  for (const Shot& shot : film.shots()) {
    if (!IsLand(shot.land())) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), ": no land called ", shot.land()));
    }
    if (shot.camera().empty() && !shot.has_orbit() && !shot.has_shoulder() &&
        !shot.has_follow()) {
      return absl::InvalidArgumentError(absl::StrCat(
          shot.id(), ": no camera keys, no orbit, no shoulder and no follow"));
    }
    if ((shot.has_shoulder() || shot.has_follow()) &&
        std::ranges::none_of(shot.players(), [&](const Player& p) {
          return p.id() == (shot.has_shoulder() ? shot.shoulder().player()
                                                : shot.follow().player());
        })) {
      return absl::InvalidArgumentError(
          absl::StrCat(shot.id(), ": no player ",
                       shot.has_shoulder() ? shot.shoulder().player()
                                           : shot.follow().player(),
                       " for the camera to look over"));
    }
  }
  return film;
}

int LandOf(const Shot& shot) { return LandNamed(shot.land()); }

Terrain TerrainOf(const world::World& world, int land) {
  return Terrain(kWorldSeed + Lands()[land].seed, ShapeOf(world, land));
}

float SpeedAt(const Shot& shot, float seconds) {
  const auto& pace = shot.pace();
  if (pace.empty()) {
    return 1.0f;
  }
  if (seconds <= pace[0].at()) {
    return pace[0].speed();
  }
  for (int i = 0; i + 1 < pace.size(); ++i) {
    const Pace& from = pace[i];
    const Pace& to = pace[i + 1];
    if (seconds < to.at()) {
      const float share = (seconds - from.at()) / (to.at() - from.at());
      return Lerp(from.speed(), to.speed(), Smooth(share));
    }
  }
  return pace[pace.size() - 1].speed();
}

float Clock::Advance(float seconds) {
  // Substeps, since the pace can change within a frame.
  constexpr int kSteps = 16;
  const float step = seconds / kSteps;
  float moved = 0.0f;
  for (int i = 0; i < kSteps; ++i) {
    moved += step * SpeedAt(shot_, film_ + (i + 0.5f) * step);
  }
  film_ += seconds;
  game_ += moved;
  return moved;
}

Vector3 Place(const Point& point, const Terrain& terrain) {
  const std::optional<float> island =
      point.island() && terrain.sky() != nullptr
          ? terrain.sky()->Top(point.x(), point.z())
          : std::nullopt;
  const float base = island        ? *island
                     : point.sea() ? Terrain::kSeaLevel
                                   : terrain.Height(point.x(), point.z());
  return {point.x(), base + point.up(), point.z()};
}

namespace {

const Player* Watcher(const Shot& shot) {
  for (const Player& player : shot.players()) {
    if (player.id() == shot.shoulder().player()) {
      return &player;
    }
  }
  return nullptr;
}

Camera3D OverShoulder(const Shot& shot, float share, bool tall,
                      const Terrain& terrain) {
  const Shoulder& shoulder = shot.shoulder();
  const Player* watcher = Watcher(shot);
  const Vector3 feet =
      watcher != nullptr ? Place(watcher->at(), terrain) : Vector3{};
  const Vector3 look = Place(shoulder.look(), terrain);
  const Vector3 forward =
      Vector3Normalize({look.x - feet.x, 0.0f, look.z - feet.z});
  const Vector3 right = {-forward.z, 0.0f, forward.x};
  const float back = Lerp(shoulder.back(), shoulder.back_end(), share);
  const Vector3 eye = {feet.x - forward.x * back + right.x * shoulder.side(),
                       feet.y + shoulder.up(),
                       feet.z - forward.z * back + right.z * shoulder.side()};
  const float fov = tall && shoulder.tall_fov() > 0.0f ? shoulder.tall_fov()
                    : shoulder.fov() > 0.0f            ? shoulder.fov()
                                                       : kFov;
  return Lens(eye, look, fov);
}

}  // namespace

Camera3D CameraAt(const Shot& shot, float seconds, bool tall,
                  const Terrain& terrain) {
  const float share = Eased(seconds / shot.seconds(), shot.ease());
  if (shot.has_shoulder()) {
    return OverShoulder(shot, share, tall, terrain);
  }
  if (tall && !shot.tall().empty()) {
    return Along(shot.tall(), seconds, shot.ease(), terrain);
  }
  if (tall && shot.has_tall_orbit()) {
    return Round(shot.tall_orbit(), share, terrain);
  }
  if (!shot.camera().empty()) {
    return Along(shot.camera(), seconds, shot.ease(), terrain);
  }
  return Round(shot.orbit(), share, terrain);
}

Stage::Stage(const Shot& shot, const Content& content)
    : shot_(shot),
      content_(content),
      dash_(ShapeOf(content.world, LandOf(shot)).dash) {
  for (const Monster& monster : shot.monsters()) {
    foes_.push_back({.spec = monster,
                     .at = {monster.at().x(), monster.at().z()},
                     .yaw = Radians(monster.yaw()),
                     .hits = std::max(monster.hits(), 1u)});
  }
  // Golden angle, for an even spread.
  constexpr float kGolden = 2.39996f;
  for (const Pack& pack : shot.packs()) {
    for (uint32_t i = 0; i < pack.count(); ++i) {
      const float out = pack.radius() * std::sqrt((i + 0.5f) / pack.count());
      const float turn = kGolden * static_cast<float>(i);
      Monster monster;
      monster.set_id(pack.first() + i);
      monster.set_kind(pack.kind());
      monster.mutable_at()->set_x(pack.center().x() + out * std::sin(turn));
      monster.mutable_at()->set_z(pack.center().z() + out * std::cos(turn));
      monster.set_face(pack.face());
      monster.set_yaw(pack.yaw());
      monster.set_charge(pack.charge());
      monster.set_charge_at(pack.charge_at() + 0.04f * static_cast<float>(i));
      monster.set_hits(pack.hits());
      monster.set_level(pack.level());
      if (pack.dies() > 0.0f) {
        monster.set_dies(pack.dies() + 0.13f * (i % 7));
      }
      foes_.push_back({.spec = monster,
                       .at = {monster.at().x(), monster.at().z()},
                       .yaw = Radians(pack.yaw()),
                       .hits = std::max(monster.hits(), 1u)});
    }
  }
}

Stage::Blow Stage::BlowOf(const Player& player, const Cast& cast) const {
  const auto skill = content_.skills.by_id.find(cast.skill());
  if (skill == content_.skills.by_id.end()) {
    return {};
  }
  const skills::Effect& effect = skill->second.effect();
  if (effect.weapon()) {
    const auto item = content_.items.by_id.find(player.weapon());
    if (item == content_.items.by_id.end()) {
      return {};
    }
    const items::Weapon& weapon = item->second.weapon();
    return {.lasts = weapon.swing_ms() / 1000.0f,
            .hits = {{.lands = weapon.hit_ms() / 1000.0f}},
            .reach = weapon.reach()};
  }
  std::vector<Hit> hits;
  for (const skills::Blow& each : effect.blows()) {
    hits.push_back({.lands = each.at_ms() / 1000.0f,
                    .push = each.push(),
                    .lift = each.lift()});
  }
  if (hits.empty()) {
    hits.push_back({.lands = effect.hit_ms() / 1000.0f, .push = effect.push()});
  }
  return {.lasts = effect.cast_ms() / 1000.0f,
          .hits = std::move(hits),
          .reach = effect.reach(),
          .all = effect.all(),
          .arc = effect.arc(),
          .blast = effect.blast()};
}

Vector2 Stage::PlayerAt(int player, float game) const {
  const Player& who = shot_.players(player);
  return Dashed(who, dash_, game).at;
}

void Stage::Land(int player, const Cast& cast, const Hit& hit, float game) {
  const Player& who = shot_.players(player);
  const Blow blow = BlowOf(who, cast);
  if (blow.reach <= 0.0f) {
    return;
  }
  const Vector2 from = PlayerAt(player, game);
  const auto alive = [](const Foe& foe) { return !foe.fallen; };
  std::vector<Foe*> struck;
  Vector2 middle = from;
  if (blow.blast > 0.0f) {
    const auto target = std::ranges::find_if(
        foes_, [&](const Foe& foe) { return foe.spec.id() == cast.target(); });
    if (target == foes_.end()) {
      return;
    }
    middle = target->at;
    for (Foe& foe : foes_) {
      if (alive(foe) && Vector2Distance(foe.at, middle) <= blow.blast) {
        struck.push_back(&foe);
      }
    }
  } else if (blow.all) {
    float facing = Radians(who.yaw());
    for (const Foe& foe : foes_) {
      if (foe.spec.id() == cast.target()) {
        facing = std::atan2(foe.at.x - from.x, foe.at.y - from.y);
      }
    }
    for (Foe& foe : foes_) {
      const Vector2 way = Vector2Subtract(foe.at, from);
      if (!alive(foe) || Vector2Length(way) > blow.reach) {
        continue;
      }
      const float off =
          std::remainder(std::atan2(way.x, way.y) - facing, 2.0f * PI);
      if (blow.arc <= 0.0f || std::abs(off) <= Radians(blow.arc) / 2) {
        struck.push_back(&foe);
      }
    }
  } else {
    // 1 m of tolerance, since a film's monsters are placed by hand.
    Foe* target = nullptr;
    Foe* nearest = nullptr;
    float best = blow.reach + 1.0f;
    for (Foe& foe : foes_) {
      if (!alive(foe)) {
        continue;
      }
      const float d = Vector2Distance(foe.at, from);
      if (foe.spec.id() == cast.target() && d <= blow.reach + 2.0f) {
        target = &foe;
      }
      if (d < best) {
        best = d;
        nearest = &foe;
      }
    }
    if (Foe* only = target != nullptr ? target : nearest) {
      struck.push_back(only);
    }
  }
  const bool last = hit.lands >= blow.hits.back().lands;
  for (Foe* foe : struck) {
    foe->fallen = last && --foe->hits == 0;
    if (hit.push > 0.0f) {
      const Vector2 origin =
          Vector2Distance(foe->at, middle) > 0.01f ? middle : from;
      const Vector2 away = Vector2Normalize(Vector2Subtract(foe->at, origin));
      foe->pushed_from = foe->at;
      foe->pushed_to = Vector2Add(foe->at, Vector2Scale(away, hit.push));
      foe->pushed_at = game;
    }
    if (hit.lift > foe->height) {
      foe->rise = std::sqrt(2.0f * kGravity * (hit.lift - foe->height));
    }
  }
}

void Stage::Step(float from, float to) {
  for (int p = 0; p < shot_.players_size(); ++p) {
    const Player& who = shot_.players(p);
    for (const Cast& cast : who.casts()) {
      for (const Hit& hit : BlowOf(who, cast).hits) {
        const float lands = cast.at() + hit.lands;
        if (lands > from && lands <= to) {
          Land(p, cast, hit, lands);
        }
      }
    }
  }
  constexpr float kPushTime = 0.3f;
  const float seconds = to - from;
  for (Foe& foe : foes_) {
    const Monster& spec = foe.spec;
    if (spec.dies() > 0.0f && to >= spec.dies()) {
      foe.fallen = true;
    }
    foe.motion = protocol::MOTION_IDLE;
    if (foe.height > 0.0f || foe.rise > 0.0f) {
      foe.height += (foe.rise - 0.5f * kGravity * seconds) * seconds;
      foe.rise -= kGravity * seconds;
      if (foe.height <= 0.0f) {
        foe.height = 0.0f;
        foe.rise = 0.0f;
      }
    }
    if (foe.pushed_at >= 0.0f && to < foe.pushed_at + kPushTime) {
      const float share = (to - foe.pushed_at) / kPushTime;
      foe.at = Vector2Lerp(foe.pushed_from, foe.pushed_to,
                           1.0f - (1.0f - share) * (1.0f - share));
      continue;
    }
    if (foe.fallen) {
      continue;
    }
    if (!spec.legs().empty()) {
      const Spot spot = Walked(spec.at(), Radians(spec.yaw()), spec.legs(), to);
      foe.at = spot.at, foe.yaw = spot.yaw, foe.motion = spot.motion;
    }
    int chased = -1;
    for (int p = 0; p < shot_.players_size(); ++p) {
      if (shot_.players(p).id() == spec.charge() && to >= spec.charge_at()) {
        chased = p;
      }
      if (shot_.players(p).id() == spec.face() && spec.legs().empty()) {
        const Vector2 at = PlayerAt(p, to);
        foe.yaw = std::atan2(at.x - foe.at.x, at.y - foe.at.y);
      }
    }
    if (chased >= 0) {
      const Vector2 at = PlayerAt(chased, to);
      const Vector2 way = Vector2Subtract(at, foe.at);
      const float distance = Vector2Length(way);
      foe.yaw = std::atan2(way.x, way.y);
      const auto kind = content_.monsters.kinds.find(spec.kind());
      const float reach = kind != content_.monsters.kinds.end()
                              ? kind->second.fight().reach()
                              : 1.0f;
      if (distance > reach) {
        const float step = std::min(kRunSpeed * seconds, distance - reach);
        foe.at = Vector2Add(foe.at, Vector2Scale(way, step / distance));
        foe.motion = protocol::MOTION_RUN;
      } else {
        foe.motion = protocol::MOTION_ATTACK;
      }
    }
  }
  // Push overlapping monsters apart.
  constexpr float kApart = 0.75f;
  for (size_t i = 0; i < foes_.size(); ++i) {
    for (size_t j = i + 1; j < foes_.size(); ++j) {
      Foe& a = foes_[i];
      Foe& b = foes_[j];
      if (a.fallen || b.fallen) {
        continue;
      }
      const Vector2 way = Vector2Subtract(b.at, a.at);
      const float distance = Vector2Length(way);
      if (distance < kApart && distance > 1e-4f) {
        const Vector2 half =
            Vector2Scale(way, 0.5f * (kApart - distance) / distance);
        a.at = Vector2Subtract(a.at, half);
        b.at = Vector2Add(b.at, half);
      }
    }
  }
}

protocol::World Stage::At(float game) {
  // Substeps, so that hits land in order.
  constexpr float kStep = 1.0f / 120.0f;
  while (now_ < game) {
    const float to = std::min(game, now_ + kStep);
    Step(now_, to);
    now_ = to;
  }

  protocol::World world;
  const int land = LandOf(shot_);
  world.set_seed(kWorldSeed + Lands()[land].seed);
  world.set_land(land);
  for (int i = 0; i < shot_.players_size(); ++i) {
    const Player& who = shot_.players(i);
    Spot spot = Dashed(who, dash_, game);
    protocol::Player* player = world.add_players();
    player->set_dashes(static_cast<uint32_t>(std::ranges::count_if(
        who.dashes(), [game](const Dash& dash) { return dash.at() <= game; })));
    player->set_id(who.id());
    player->set_name(who.name());
    const uint32_t level = who.level() > 0 ? who.level() : 10;
    player->set_level(level);
    // Same formula as the server's levels.
    player->set_max_health(100 + 20 * (level - 1));
    player->set_health(player->max_health());
    player->set_weapon(who.weapon());
    if (who.has_looks()) {
      *player->mutable_looks() = who.looks();
    }
    for (const uint32_t item : who.wearing()) {
      player->add_wearing(item);
    }
    const auto facing = [&](uint32_t id) {
      for (const Foe& foe : foes_) {
        if (foe.spec.id() == id) {
          spot.yaw = std::atan2(foe.at.x - spot.at.x, foe.at.y - spot.at.y);
        }
      }
    };
    if (spot.motion == protocol::MOTION_IDLE && who.face() != 0) {
      facing(who.face());
    }
    if (spot.motion == protocol::MOTION_IDLE && shot_.has_shoulder() &&
        shot_.shoulder().player() == who.id()) {
      const Point& look = shot_.shoulder().look();
      spot.yaw = std::atan2(look.x() - spot.at.x, look.z() - spot.at.y);
    }
    uint32_t casts = 0;
    for (const Cast& cast : who.casts()) {
      if (cast.at() > game) {
        continue;
      }
      ++casts;
      if (game < cast.at() + BlowOf(who, cast).lasts) {
        spot.motion = protocol::MOTION_SKILL;
        player->set_skill(cast.skill());
        player->set_target(cast.target());
        facing(cast.target());
      }
    }
    for (const Gesture& gesture : who.gestures()) {
      if (gesture.at() > game) {
        continue;
      }
      ++casts;
      const bool over =
          gesture.lasts() > 0.0f && game > gesture.at() + gesture.lasts();
      player->set_emote(
          over || spot.motion != protocol::MOTION_IDLE ? 0 : gesture.emote());
    }
    player->set_casts(casts);
    player->set_drawn_height(spot.up);
    player->set_drawn_x(spot.at.x);
    player->set_drawn_z(spot.at.y);
    player->set_yaw(spot.yaw);
    player->set_motion(spot.motion);
  }
  if (shot_.players_size() > 0) {
    world.set_you(shot_.players(0).id());
  }
  for (const Foe& foe : foes_) {
    protocol::Monster* monster = world.add_monsters();
    monster->set_id(foe.spec.id());
    monster->set_kind(foe.spec.kind());
    monster->set_level(foe.spec.level() > 0 ? foe.spec.level() : 5);
    const auto kind = content_.monsters.kinds.find(foe.spec.kind());
    const uint32_t health =
        kind != content_.monsters.kinds.end() ? kind->second.max_health() : 80;
    monster->set_max_health(health);
    monster->set_health(foe.fallen ? 0 : health);
    monster->set_drawn_x(foe.at.x);
    monster->set_drawn_z(foe.at.y);
    monster->set_height(foe.height);
    monster->set_yaw(foe.yaw);
    monster->set_corrupted(foe.spec.corrupted());
    monster->set_faction(foe.spec.faction());
    monster->set_motion(foe.fallen ? protocol::MOTION_DEAD : foe.motion);
  }
  for (int i = 0; i < shot_.npcs_size(); ++i) {
    const Npc& who = shot_.npcs(i);
    const Spot spot = Walked(who.at(), Radians(who.yaw()), who.legs(), game);
    protocol::Npc* npc = world.add_npcs();
    npc->set_id(i + 1);
    npc->set_kind(who.kind());
    npc->set_drawn_x(spot.at.x);
    npc->set_drawn_z(spot.at.y);
    npc->set_yaw(spot.yaw);
    if (spot.motion != protocol::MOTION_IDLE) {
      constexpr uint32_t kSoon = 200;
      const Spot soon = Walked(who.at(), Radians(who.yaw()), who.legs(),
                               game + kSoon / 1000.0f);
      npc->set_to_x_cm(std::lround(100.0f * (soon.at.x - spot.at.x)));
      npc->set_to_z_cm(std::lround(100.0f * (soon.at.y - spot.at.y)));
      npc->set_arrives_in(kSoon);
    }
  }
  return world;
}

void Level(const Shot& shot, const Terrain& terrain, protocol::World& world) {
  for (int i = 0; i < shot.players_size(); ++i) {
    const Point& at = shot.players(i).at();
    if (at.island()) {
      world.mutable_players(i)->set_drawn_height(
          Place(at, terrain).y - terrain.Height(at.x(), at.z()));
    } else if (at.sea()) {
      protocol::Player& player = *world.mutable_players(i);
      const float ground = terrain.Height(player.drawn_x(), player.drawn_z());
      player.set_drawn_height(Terrain::kSeaLevel + player.drawn_height() -
                              ground);
    }
  }
}

std::vector<std::string> Overlaps(const Shot& shot, const Content& content,
                                  const Terrain& terrain) {
  constexpr float kStep = 0.1f;
  Stage stage(shot, content);
  Clock clock(shot);
  std::set<std::string> seen;
  std::vector<std::string> found;
  const auto check = [&](const std::string& who, float x, float z, float up) {
    const float level = terrain.Height(x, z) + up;
    if (!terrain.HasGround(x, z) || terrain.RoomAt(0, x, z, level) ||
        !seen.insert(who).second) {
      return;
    }
    found.push_back(absl::StrFormat("%s: %s at %.1f s, x %.1f z %.1f",
                                    shot.id(), who, clock.film(), x, z));
  };
  while (clock.film() < shot.seconds()) {
    protocol::World world = stage.At(clock.game());
    Level(shot, terrain, world);
    for (const protocol::Player& player : world.players()) {
      check(absl::StrCat("player ", player.id()), player.drawn_x(),
            player.drawn_z(), player.drawn_height());
    }
    for (const protocol::Monster& monster : world.monsters()) {
      if (monster.health() > 0) {
        check(absl::StrCat("monster ", monster.id()), monster.drawn_x(),
              monster.drawn_z(), monster.height());
      }
    }
    clock.Advance(kStep);
  }
  return found;
}

}  // namespace nanommo::cinema
