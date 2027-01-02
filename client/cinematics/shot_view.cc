#include "client/cinematics/shot_view.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

#include "client/scenery/atmosphere.h"
#include "client/scenery/daylight.h"
#include "client/scenery/fireworks.h"
#include "common/content/looks.h"
#include "common/terrain/blight.h"
#include "common/terrain/ground.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/sky_islands.h"

namespace nanommo::cinema {

namespace {

// Meters, for a player and for an NPC without a height.
constexpr float kGrown = 1.85f;

// Share of a figure's height that the eyes are at.
constexpr float kEyes = 0.9f;

// Meters that the camera of a portrait keeps from the ground.
constexpr float kClear = 0.3f;

int DeckAt(const Terrain& terrain, float x, float z) {
  if (terrain.RoomWith(x, z, HouseRoom::kWall) >= 0) {
    return HouseRoom::kStorey;
  }
  return std::ranges::any_of(terrain.bridges(),
                             [&](const Bridge& bridge) {
                               return bridge.Away(x, z, 0.0f) == 0.0f;
                             })
             ? Bridge::kStorey
             : 0;
}

std::vector<Blighted> PatchesAt(const Shot& shot, float now) {
  std::vector<Blighted> patches;
  for (const Patch& patch : shot.patches()) {
    const float lasts = patch.spread_at() - patch.spreads_at();
    patches.push_back(
        {.id = static_cast<uint32_t>(patches.size()) + 1,
         .x = patch.at().x(),
         .z = patch.at().z(),
         .radius = patch.radius(),
         .grown = lasts > 0.0f ? std::clamp((now - patch.spreads_at()) / lasts,
                                            0.0f, 1.0f)
                               : 1.0f,
         .fog = patch.fog()});
  }
  return patches;
}

void PutOnDecks(const Shot& shot, const Terrain& terrain,
                protocol::World& world) {
  for (int k = 0; k < world.players_size(); ++k) {
    protocol::Player& player = *world.mutable_players(k);
    if (shot.players(k).at().island()) {
      player.set_storey(SkyIslands::kStorey);
    } else if (!shot.players(k).wades()) {
      player.set_storey(DeckAt(terrain, player.drawn_x(), player.drawn_z()));
    }
  }
  for (protocol::Monster& monster : *world.mutable_monsters()) {
    const bool aloft =
        std::ranges::any_of(shot.monsters(), [&monster](const Monster& spec) {
          return spec.id() == monster.id() && spec.at().island();
        });
    monster.set_storey(
        aloft ? SkyIslands::kStorey
              : DeckAt(terrain, monster.drawn_x(), monster.drawn_z()));
  }
  for (protocol::Npc& npc : *world.mutable_npcs()) {
    npc.set_storey(DeckAt(terrain, npc.drawn_x(), npc.drawn_z()));
  }
}

// What a shot changes of the land's atmosphere.
void Adjust(const Sky& given, Atmosphere& sky) {
  if (given.fog_near() > 0.0f) {
    sky.fog_near = given.fog_near();
  }
  if (given.fog_far() > 0.0f) {
    sky.fog_far = given.fog_far();
  }
  if (given.has_sun()) {
    sky.sun = {given.sun().x(), given.sun().y(), given.sun().z()};
  }
  if (given.light() > 0.0f) {
    for (float& c : sky.sunlight) {
      c *= given.light();
    }
    for (float& c : sky.ambient) {
      c *= given.light();
    }
  }
  if (given.has_cloudiness()) {
    sky.cloudiness = given.cloudiness();
  }
}

protocol::Sky SkyAt(const Shot& shot, protocol::Weather weather, float now) {
  const Sky& given = shot.sky();
  protocol::Sky sky;
  const float day = given.has_day() ? given.day() : 0.5f;
  sky.set_day(std::fmod(day + given.days() * now, 1.0f));
  sky.set_weather(weather);
  const float share = std::clamp(now / shot.seconds(), 0.0f, 1.0f);
  sky.set_strength(given.has_strength_to()
                       ? Lerp(given.strength(), given.strength_to(), share)
                       : given.strength());
  const bool gale =
      weather == protocol::WEATHER_STORM || weather == protocol::WEATHER_FIRE;
  sky.set_wind_x(given.has_wind_x() ? given.wind_x() : gale ? 5.0f : 1.2f);
  sky.set_wind_z(given.has_wind_z() ? given.wind_z() : gale ? 2.0f : 0.5f);
  return sky;
}

bool WeatherNamed(const Shot& shot, protocol::Weather& weather) {
  return shot.sky().weather().empty() ||
         protocol::Weather_Parse("WEATHER_" + shot.sky().weather(), &weather);
}

// Moves the points of a shot, wherever the messages in it have them.
void Move(google::protobuf::Message& message, nanommo::Place by) {
  if (message.GetDescriptor() == Point::descriptor()) {
    Point& point = static_cast<Point&>(message);
    point.set_x(point.x() + by.x);
    point.set_z(point.z() + by.z);
    return;
  }
  const google::protobuf::Reflection& reflection = *message.GetReflection();
  std::vector<const google::protobuf::FieldDescriptor*> fields;
  reflection.ListFields(message, &fields);
  for (const google::protobuf::FieldDescriptor* field : fields) {
    if (field->cpp_type() !=
        google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE) {
      continue;
    }
    if (!field->is_repeated()) {
      Move(*reflection.MutableMessage(&message, field), by);
      continue;
    }
    for (int i = 0; i < reflection.FieldSize(message, field); ++i) {
      Move(*reflection.MutableRepeatedMessage(&message, field, i), by);
    }
  }
}

Shot Moved(Shot shot, nanommo::Place by) {
  if (by.x != 0.0f || by.z != 0.0f) {
    Move(shot, by);
  }
  return shot;
}

const Figure* PlayerOf(const std::vector<Figure>& figures, uint32_t id) {
  const auto player = std::ranges::find_if(figures, [id](const Figure& figure) {
    return figure.id == id && !figure.monster && !figure.npc;
  });
  return player != figures.end() ? &*player : nullptr;
}

const Figure* NpcOf(const std::vector<Figure>& figures, uint32_t id) {
  const auto npc = std::ranges::find_if(figures, [id](const Figure& figure) {
    return figure.id == id && figure.npc;
  });
  return npc != figures.end() ? &*npc : nullptr;
}

// Complete, since the client would derive those that are unset from the id in
// the shot.
protocol::Looks LooksOf(const protocol::Player& player,
                        const Content& content) {
  protocol::Looks derived =
      DerivedLooks(content.figures, content.rig, player.id());
  if (!player.has_looks()) {
    return derived;
  }
  protocol::Looks looks = player.looks();
  if (!looks.has_eyes()) {
    looks.set_eyes(derived.eyes());
  }
  if (!looks.has_eye_lines()) {
    looks.set_eye_lines(derived.eye_lines());
  }
  if (!looks.has_mouth()) {
    looks.set_mouth(derived.mouth());
  }
  return looks;
}

}  // namespace

absl::Status CheckScene(const Shot& shot, const Content& content,
                        Renderer& renderer) {
  const int terminals = content.world.lands(LandOf(shot)).terminals_size();
  if (shot.has_touch() &&
      (shot.touch().terminal() < 1 ||
       static_cast<int>(shot.touch().terminal()) > terminals)) {
    return absl::InvalidArgumentError(
        absl::StrCat(shot.land(), " has ", terminals, " terminals"));
  }
  protocol::Weather weather = protocol::WEATHER_CLEAR;
  if (!WeatherNamed(shot, weather)) {
    return absl::InvalidArgumentError(
        absl::StrCat("no weather called ", shot.sky().weather()));
  }
  for (const Firework& firework : shot.fireworks()) {
    if (renderer.fireworks().Find(firework.kind()) == nullptr) {
      return absl::InvalidArgumentError(
          absl::StrCat("no firework called ", firework.kind()));
    }
  }
  return absl::OkStatus();
}

void Dress(const protocol::Player& player, const Content& content, Shot& shot) {
  for (Player& cast : *shot.mutable_players()) {
    if (!cast.you()) {
      continue;
    }
    cast.set_name(player.name());
    cast.set_level(player.level());
    cast.set_weapon(player.weapon());
    cast.set_faction(player.faction());
    *cast.mutable_looks() = LooksOf(player, content);
    cast.clear_wearing();
    for (const uint32_t id : player.wearing()) {
      const auto item = content.items.by_id.find(id);
      if (item != content.items.by_id.end() && !item->second.has_mount()) {
        cast.add_wearing(id);
      }
    }
  }
}

void ShotView::Pyrotechnician::Update(float game, Vector3 eye,
                                      Fireworks& fireworks) {
  for (int i = 0; i < shot_.fireworks_size(); ++i) {
    const Firework& firework = shot_.fireworks(i);
    const float since =
        game - firework.bursts() + fireworks.Find(firework.kind())->climbs();
    if (!lit_[i] && since >= 0.0f) {
      lit_[i] = true;
      fireworks.Launch(RocketOf(i, since, eye));
    }
  }
}

Rocket ShotView::Pyrotechnician::RocketOf(int i, float age, Vector3 eye) const {
  const Firework& firework = shot_.fireworks(i);
  Rocket rocket{.kind = firework.kind(),
                .burst = cinema::Place(firework.at(), terrain_),
                .size = firework.size() > 0.0f ? firework.size() : 1.0f,
                .seed = static_cast<uint32_t>(i) + 1,
                .age = age};
  Point below = firework.at();
  below.set_up(0.0f);
  rocket.from =
      cinema::Place(firework.has_from() ? firework.from() : below, terrain_);
  rocket.yaw = firework.has_yaw()
                   ? firework.yaw() * DEG2RAD
                   : std::atan2(eye.x - rocket.burst.x, eye.z - rocket.burst.z);
  for (const uint32_t color : firework.colors()) {
    rocket.colors.push_back(GetColor(color));
  }
  return rocket;
}

ShotView::ShotView(Shot shot, const Content& content, Studio studio)
    : shot_(Moved(std::move(shot), studio.terrain.middle())),
      content_(content),
      studio_(studio),
      land_(LandOf(shot_)),
      clock_(shot_),
      stage_(shot_, content),
      pyrotechnician_(shot_, studio.terrain) {
  static_cast<void>(WeatherNamed(shot_, weather_));
  studio_.renderer.set_adjust(
      [this](Atmosphere& sky) { Adjust(shot_.sky(), sky); });
  if (shot_.sky().has_wetness()) {
    studio_.renderer.weather().set_wetness(shot_.sky().wetness());
  }
}

ShotView::~ShotView() { studio_.renderer.set_adjust(nullptr); }

void ShotView::set_lobby(const Lobby* lobby, uint32_t faction) {
  lobby_ = lobby;
  lobby_faction_ = faction;
}

std::optional<protocol::Sky> ShotView::sky() const {
  return shot_.sky().has_day() || !shot_.sky().weather().empty()
             ? std::optional(SkyAt(shot_, weather_, clock_.film()))
             : std::nullopt;
}

float ShotView::HeightOf(const Figure& figure) const {
  const Position at{
      .x = figure.position.x, .z = figure.position.z, .storey = figure.storey};
  if (figure.elevation > 0.0f) {
    return studio_.terrain.Rest(at) + figure.elevation;
  }
  return lobby_ != nullptr &&
                 lobby_->Inside(figure.position.x, figure.position.z)
             ? lobby_->floor()
             : studio_.terrain.Rest(at);
}

std::vector<Figure> ShotView::Figures() {
  protocol::World world = stage_.At(clock_.game());
  Level(shot_, studio_.terrain, world);
  PutOnDecks(shot_, studio_.terrain, world);
  for (protocol::Player& player : *world.mutable_players()) {
    if (lobby_ != nullptr && player.faction() == 0) {
      player.set_faction(lobby_faction_);
    }
  }
  const WorldGround ground(studio_.terrain);
  std::vector<Figure> figures = studio_.animator.Update(world, moved_, &ground);
  for (Figure& figure : figures) {
    figure.position.y = HeightOf(figure);
  }
  return figures;
}

void ShotView::Follow(const std::vector<Figure>& figures) {
  const cinema::Follow& follow = shot_.follow();
  const Figure* player = PlayerOf(figures, follow.player());
  if (player == nullptr) {
    return;
  }
  const float share = clock_.film() / shot_.seconds();
  follows_.Face(std::lerp(follow.yaw(), follow.yaw_end(), share) * DEG2RAD);
  const float tilt = follow.tilt() > 0.0f ? follow.tilt() : 22.0f;
  const float back = follow.back() > 0.0f ? follow.back() : 15.0f;
  follows_.Update(player->position, 0.0f, tilt * DEG2RAD - follows_.pitch(),
                  1.0f - back / follows_.wanted(), studio_.terrain,
                  studio_.renderer.bulks(), moved_, studio_.renderer.inside());
}

Camera3D ShotView::Close(const std::vector<Figure>& figures, bool tall) {
  const Portrait& portrait = shot_.portrait();
  const Figure* figure = portrait.npc() != 0
                             ? NpcOf(figures, portrait.npc())
                             : PlayerOf(figures, portrait.player());
  if (figure == nullptr) {
    return GameCamera();
  }
  if (!faced_) {
    faced_ = figure->yaw;
  }
  const float share = clock_.film() / shot_.seconds();
  const float back = (portrait.back() > 0.0f ? portrait.back() : 2.2f) -
                     portrait.drift() * share;
  const float angle = *faced_ + portrait.turn() * DEG2RAD;
  const Vector3 out = {std::sin(angle), 0.0f, std::cos(angle)};
  const Vector3 right = {out.z, 0.0f, -out.x};
  const float eyes = kEyes * (figure->height > 0.0f ? figure->height : kGrown);
  const float side = tall ? 0.0f : portrait.side();
  const Vector3 look = Vector3Add(
      figure->position, Vector3{-side * right.x, eyes, -side * right.z});
  Vector3 eye = Vector3Add(look, Vector3Scale(out, back));
  eye.y = std::max(eye.y, studio_.terrain.Height(eye.x, eye.z) + kClear);
  return {.position = eye,
          .target = look,
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = portrait.fov() > 0.0f ? portrait.fov() : 32.0f,
          .projection = CAMERA_PERSPECTIVE};
}

Camera3D ShotView::CameraOf(const std::vector<Figure>& figures, bool tall) {
  if (shot_.has_portrait()) {
    return Close(figures, tall);
  }
  if (shot_.has_follow()) {
    Follow(figures);
    return follows_.camera();
  }
  return CameraAt(shot_, clock_.film(), tall, studio_.terrain);
}

void ShotView::Update(bool tall, WireLook own, Vector2 here) {
  Renderer& renderer = studio_.renderer;
  std::vector<Figure> figures = Figures();
  const Camera3D camera = CameraOf(figures, tall);
  renderer.set_figures(std::move(figures));
  renderer.set_blighted(PatchesAt(shot_, clock_.film()));
  renderer.set_camera(camera, shot_.has_follow());
  if (const std::optional<protocol::Sky> shown = sky()) {
    renderer.set_sky(*shown,
                     {.day_night = shot_.sky().has_day(), .weather = true});
  }
  renderer.Animate(moved_);
  pyrotechnician_.Update(clock_.game(), renderer.camera().position,
                         renderer.fireworks());
  TouchTerminal(own, here);
}

void ShotView::TouchTerminal(WireLook own, Vector2 here) {
  if (shot_.has_touch() && !touched_ && clock_.game() >= shot_.touch().at()) {
    touched_ = true;
    const int terminal = static_cast<int>(shot_.touch().terminal()) - 1;
    const world::Terminal& pane =
        content_.world.lands(land_).terminals(terminal);
    const nanommo::Place at =
        studio_.terrain.InWorld({.x = pane.x(), .z = pane.z()});
    studio_.glass.Touch(terminal, {at.x, at.z});
  }
  studio_.glass.Update(moved_, own, here, studio_.renderer.wires());
  studio_.renderer.set_lit_pane(studio_.glass.terminal(), studio_.glass.lit());
}

}  // namespace nanommo::cinema
