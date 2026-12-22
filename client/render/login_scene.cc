#include "client/render/login_scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/render/graphics.h"
#include "client/render/triangles.h"
#include "client/scenery/shapes.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// The biome whose lava, ash and embers it borrows.
constexpr const char* kLand = "Ashlands";

// In meters, the row the gates stand in, and from one to the next.
constexpr float kGateRow = 17.0f;
constexpr float kGatesApart = 8.6f;
constexpr float kGateSunk = 9.0f;
constexpr float kGateReach = 9.0f;

constexpr Vector3 kFire{-3.5f, 0.0f, -0.2f};
// In meters over the lava, just under the ground's own.
constexpr float kFloor = 1.98f;
// A brazier's, between the line and the newcomer.
constexpr Vector3 kBowl{4.5f, 0.0f, -4.6f};
constexpr float kLine = -2.9f;
constexpr float kForward = 1.5f;
// The share of the way along the line that's left after a step forward.
constexpr float kStepIn = 0.82f;
constexpr float kApart = 1.75f;
constexpr Vector3 kNewcomer{6.6f, 0.0f, -2.4f};
constexpr uint32_t kDraft = 0xFFFFFFFFu;

// In m/s, slower than a player's.
constexpr float kStroll = 1.3f;
constexpr float kFormTime = 1.3f;

constexpr Color kSides{38, 35, 43, 255};
constexpr Color kTops{66, 60, 66, 255};
constexpr Color kGateStone{104, 94, 92, 255};
constexpr Color kSlopeRock{30, 26, 34, 255};
constexpr Color kSlopeAsh{52, 45, 52, 255};

constexpr std::array<Color, 8> kLights = {{{255, 158, 58, 255},
                                           {96, 178, 255, 255},
                                           {166, 116, 255, 255},
                                           {92, 226, 156, 255},
                                           {255, 104, 132, 255},
                                           {255, 214, 104, 255},
                                           {72, 214, 220, 255},
                                           {206, 214, 255, 255}}};

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

float Unit(uint32_t seed, int i, int die) { return Roll(seed, i, die); }

// Leading goes ahead and the value follows it, which starts and stops softly.
void Follow(float& value, float& leading, float to, float rate, float seconds) {
  constexpr float kStep = 1.0f / 240.0f;
  for (float left = seconds; left > 0.0f; left -= kStep) {
    const float share = 1.0f - std::exp(-rate * std::min(left, kStep));
    leading += (to - leading) * share;
    value += (leading - value) * share;
  }
}

float Toward(float from, float to, float step) {
  return from + std::clamp(to - from, -step, step);
}

float TurnToward(float from, float to, float step) {
  return from + std::clamp(std::remainder(to - from, kTurn), -step, step);
}

IslandShape CampShape() {
  IslandShape shape;
  shape.clearing = 13.0f;
  shape.clearing_fade = 15.0f;
  shape.clearing_flat = 0.0f;
  shape.relief = {.height = -8.0f,
                  .hills = 3.0f,
                  .peaks = 0.0f,
                  .hill_scale = 14.0f,
                  .peak_scale = 140.0f,
                  .coast_falls = 0.5f,
                  .sea_floor = -8.0f,
                  .beach_top = 1.0f};
  shape.trees.lowest = 500.0f;
  shape.trees.highest = 501.0f;
  return shape;
}

// Dark cliffs near the camera frame it, and lower ones lead in to the camp.
std::vector<Stack> Stacks() {
  return {
      // On the shore, to each side of the first view.
      {-21.0f, 66.0f, 7.5f, 15.0f, 0.8f},
      {-29.0f, 58.0f, 8.0f, 21.0f, 0.7f},
      {-15.5f, 57.0f, 4.0f, 5.5f, 1.0f},
      {23.0f, 62.0f, 7.0f, 12.0f, 0.9f},
      {32.0f, 55.0f, 9.0f, 18.0f, 0.7f},
      {16.5f, 54.0f, 3.2f, 3.4f, 1.0f},
      // Out in the lava.
      {-34.0f, 26.0f, 7.0f, 13.0f, 0.9f},
      {-25.0f, 19.0f, 3.6f, 5.0f, 1.0f},
      {36.0f, 22.0f, 6.5f, 11.0f, 0.9f},
      {27.0f, 12.0f, 3.4f, 4.6f, 1.0f},
      {-52.0f, -4.0f, 9.0f, 19.0f, 0.8f},
      {55.0f, -12.0f, 10.0f, 17.0f, 0.8f},
      {-38.0f, -34.0f, 7.0f, 12.0f, 0.9f},
      {42.0f, -44.0f, 8.0f, 13.0f, 0.9f},
      {8.0f, 45.0f, 2.2f, 1.4f, 0.8f},
      {-7.0f, 39.0f, 2.8f, 1.9f, 0.8f},
      // Round the camp, open toward the gates and the volcano.
      {-13.5f, -1.0f, 4.6f, 6.0f, 0.8f},
      {-12.0f, -8.0f, 4.6f, 8.5f, 0.8f},
      {-7.5f, -11.5f, 3.2f, 4.4f, 0.9f},
      {-12.5f, 6.0f, 3.2f, 2.6f, 0.9f},
      {16.0f, -4.0f, 4.4f, 7.0f, 0.8f},
      {13.5f, -10.0f, 4.0f, 9.0f, 0.8f},
      {8.5f, -12.5f, 3.0f, 3.6f, 0.9f},
      {14.0f, 4.5f, 3.0f, 2.2f, 0.9f},
      {0.0f, -14.0f, 3.4f, 1.5f, 0.6f},
      // Its floor, and the way down to the gates.
      {0.5f, -1.5f, 10.5f, kFloor, 0.03f, 0.10f},
      {-1.5f, 10.5f, 3.4f, 1.3f, 0.3f, 0.3f},
      {2.6f, 13.0f, 2.6f, 0.7f, 0.3f, 0.3f},
  };
}

Model Built(const std::vector<Face>& faces, Shader shader) {
  Triangles triangles;
  for (const Face& face : faces) {
    triangles.Add(face.a, face.b, face.c, face.color);
  }
  Model model = LoadModelFromMesh(triangles.Upload());
  model.materials[0].shader = shader;
  return model;
}

Model Ribbon(const std::vector<RunCorner>& corners, Shader shader) {
  Mesh mesh{};
  const auto count = static_cast<int>(corners.size());
  mesh.vertexCount = count;
  mesh.triangleCount = count / 3;
  // UnloadModel frees them, which calls for raylib's memory.
  mesh.vertices = static_cast<float*>(MemAlloc(3 * count * sizeof(float)));
  mesh.texcoords = static_cast<float*>(MemAlloc(2 * count * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(4 * count));
  for (int i = 0; i < count; ++i) {
    const RunCorner& corner = corners[i];
    mesh.vertices[3 * i] = corner.at.x;
    mesh.vertices[3 * i + 1] = corner.at.y;
    mesh.vertices[3 * i + 2] = corner.at.z;
    mesh.texcoords[2 * i] = corner.across;
    mesh.texcoords[2 * i + 1] = corner.down;
    mesh.colors[4 * i] = 255;
    mesh.colors[4 * i + 1] = 255;
    mesh.colors[4 * i + 2] = 255;
    mesh.colors[4 * i + 3] = static_cast<unsigned char>(255.0f * corner.heat);
  }
  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].shader = shader;
  return model;
}

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

enum Kind : int { kMist = 0, kGlow = 1, kLava = 2, kGate = 3 };

void Use(Shader shader, Kind kind, float shine) {
  rlDrawRenderBatchActive();
  const int number = kind;
  Set(shader, "kind", &number, SHADER_UNIFORM_INT);
  Set(shader, "shine", &shine, SHADER_UNIFORM_FLOAT);
}

void Corner(Vector3 at, float u, float v) {
  rlTexCoord2f(u, v);
  rlVertex3f(at.x, at.y, at.z);
}

// The card's number goes in the whole part of its coordinates.
void Card(Vector3 middle, Vector3 right, Vector3 up, Color color, int number) {
  constexpr float kIn = 0.002f;
  const auto at = [&](float x, float y) {
    return Vector3Add(middle,
                      Vector3Add(Vector3Scale(right, x), Vector3Scale(up, y)));
  };
  const float n = static_cast<float>(number);
  const float low = n + kIn;
  const float high = n + 1.0f - kIn;
  rlColor4ub(color.r, color.g, color.b, color.a);
  Corner(at(-1.0f, -1.0f), low, low);
  Corner(at(1.0f, -1.0f), high, low);
  Corner(at(1.0f, 1.0f), high, high);
  Corner(at(-1.0f, -1.0f), low, low);
  Corner(at(1.0f, 1.0f), high, high);
  Corner(at(-1.0f, 1.0f), low, high);
}

Color WithAlpha(Color color, float alpha) {
  color.a = static_cast<unsigned char>(255.0f * std::clamp(alpha, 0.0f, 1.0f));
  return color;
}

struct Sides {
  Vector3 right;
  Vector3 up;
};

Sides SidesOf(const Camera3D& camera) {
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  return {.right = right, .up = Vector3CrossProduct(right, ahead)};
}

// After the biome's own light, which it takes the place of.
void Dusk(Atmosphere& a) {
  a.sky = {0.225f, 0.155f, 0.205f};
  a.zenith = {0.008f, 0.026f, 0.115f};
  a.fog_near = 30.0f;
  a.fog_far = 460.0f;
  a.sun = {0.02f, 0.17f, -1.0f};
  a.sunlight = {0.85f, 0.55f, 0.34f};
  a.ambient = {0.14f, 0.16f, 0.27f};
  a.sky_tint = {0.85f, 0.95f, 1.25f};
  a.ground_tint = {0.9f, 0.75f, 0.65f};
  a.bounce = {0.10f, 0.05f, 0.025f};
  a.disc = {2.6f, 1.75f, 1.05f};
  a.disc_low = a.disc;
  a.disc_size = 5.0f;
  a.swell = 1.5f;
  a.sky_glow = 1.3f;
  a.rays = 0;
  a.moon = 0.0f;
  a.cloudiness = 0.0f;
  a.stars = 1.0f;
  a.lamplight = 0.0f;
  a.rim = {0.75f, 0.50f, 0.36f};
  a.haze = std::min(a.haze, 0.12f);
  a.haze_height = 5.0f;
  a.bloom = 0.22f;
  a.soft_bloom = 0.10f;
  a.bloom_reach = 1.4f;
  a.lift = {0.004f, 0.005f, 0.018f};
  a.gamma = {1.0f, 1.0f, 1.0f};
  a.gain = {1.03f, 1.0f, 0.98f};
}

Look Ashen(int land) {
  Look look = LookOf(land);
  look.sand = {52, 47, 52, 255};
  look.grass = look.sand;
  look.rock = {44, 40, 47, 255};
  look.sea.plate = 5.2f;
  look.sea.seam_width = 0.24f;
  look.sea.seam_glow = 2.0f;
  look.sea.emission = 0.2f;
  look.sea.crust = {24, 19, 22, 255};
  return look;
}

}  // namespace

Color GateLight(const std::string& world) {
  uint32_t sum = 2166136261u;
  for (const char letter : world) {
    sum = (sum ^ static_cast<unsigned char>(letter)) * 16777619u;
  }
  // Gives the worlds that nanoMMO's own servers run a color that suits them.
  constexpr int kSuits = 1482;
  return kLights[Hash(sum, kSuits, 3) % kLights.size()];
}

LoginScene::LoginScene(Renderer& renderer, const Content& content)
    : renderer_(renderer),
      items_(content.items),
      terrain_(77, CampShape()),
      volcano_{.x = 0.0f,
               .z = -150.0f,
               .radius = 104.0f,
               .height = 84.0f,
               .crater = 12.0f,
               .seed = 12},
      shader_(LoadGlslFiles("login.vert", "login.frag")) {
  const int land = LandNamed(kLand);
  // The game sets its own once in a world.
  renderer_.set_grass(GrassDetail::kOff);
  renderer_.set_terrain(terrain_, land, Ashen(land));
  renderer_.set_cubes({});
  renderer_.set_ground({});
  renderer_.set_telegraphs({});
  renderer_.set_target(0);
  renderer_.set_destination(std::nullopt);
  renderer_.set_flag(std::nullopt);
  renderer_.set_clear(1.0f);
  const auto on_ground = [this](Vector3 at, float over) {
    return Vector3{at.x, terrain_.Height(at.x, at.z) + over, at.z};
  };
  renderer_.set_campfires(
      {on_ground(kFire, 0.0f), on_ground(kBowl, kBrazier - 0.12f)}, 0.42f);
  renderer_.set_finish(Dusk);
  protocol::Sky sky;
  sky.set_day(0.76f);
  sky.set_wind_x(0.5f);
  sky.set_wind_z(0.2f);
  renderer_.set_sky(sky, {.day_night = true, .weather = false});

  const Shader world = renderer_.world_shader();
  slopes_ = Built(VolcanoSlopes(volcano_, kSlopeRock, kSlopeAsh), world);
  runs_ = Ribbon(LavaRuns(volcano_, 17), shader_);
  columns_ = Built(BasaltColumns(Stacks(), kSides, kTops, 41), world);
  stones_ = Built(ArchStones(arch_, kGateStone, 5), world);
  core_ = Built(ArchCore(arch_), world);
  brazier_ = Built(BrazierStones(kGateStone, 3), world);
}

LoginScene::~LoginScene() {
  renderer_.set_props({});
  renderer_.set_lamps({});
  renderer_.set_campfires({});
  renderer_.set_finish(nullptr);
  renderer_.set_figures({});
  for (const Model& model :
       {slopes_, runs_, columns_, stones_, core_, brazier_}) {
    UnloadModel(model);
  }
  UnloadShader(shader_);
}

void LoginScene::Update(const LoginView& view, float seconds, float width,
                        float height) {
  clock_ += seconds;
  aspect_ = width / std::max(height, 1.0f);
  if (!placed_) {
    // Back from the world, it starts where the player is.
    placed_ = true;
    along_ = leading_ = static_cast<float>(view.place);
  }
  MoveGates(view, seconds);
  MoveCharacters(view, seconds);
  MoveCamera(view, seconds, aspect_);
  renderer_.Animate(seconds);
  Locate(view, width, height);
}

void LoginScene::MoveGates(const LoginView& view, float seconds) {
  const bool there = view.place != LoginView::Place::kShore;
  const int count = static_cast<int>(view.worlds.size());
  for (auto& [name, gate] : gates_) {
    const bool listed =
        there && std::ranges::any_of(
                     view.worlds,
                     [&](const LoginView::World& w) { return w.name == name; });
    if (!listed) {
      Follow(gate.risen, gate.rising, 0.0f, 2.2f, seconds);
      gate.lit = Toward(gate.lit, 0.0f, seconds);
    }
  }
  std::erase_if(gates_, [](const auto& entry) {
    return entry.second.risen < 0.002f && entry.second.rising < 0.002f &&
           entry.second.wait <= 0.0f;
  });
  std::vector<Prop> props = {{.model = &slopes_}, {.model = &columns_}};
  // The slopes are too far to cast a shadow here, and the columns do.
  props[0].reach = 0.0f;
  props[1].reach = 1000.0f;
  props.push_back(
      {.model = &brazier_,
       .at = {kBowl.x, terrain_.Height(kBowl.x, kBowl.z), kBowl.z}});
  std::vector<PointLight> lamps;
  if (there) {
    for (int i = 0; i < count; ++i) {
      const LoginView::World& world = view.worlds[i];
      const float across =
          (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)) *
          kGatesApart;
      const auto [entry, added] = gates_.try_emplace(world.name);
      Gate& gate = entry->second;
      const float bend = 0.012f * std::min(across * across, 400.0f);
      if (added) {
        gate.at.x = across;
        gate.light = GateLight(world.name);
        gate.wait = 0.5f + 0.35f * std::abs(static_cast<float>(i) -
                                            static_cast<float>(view.world));
      }
      gate.at.x += (across - gate.at.x) * (1.0f - std::exp(-3.0f * seconds));
      gate.at.z = kGateRow + bend;
      gate.wait -= seconds;
      if (gate.wait > 0.0f) {
        gate.rising = std::max(gate.rising, 0.003f);
        continue;
      }
      Follow(gate.risen, gate.rising, 1.0f, 2.2f, seconds);
      const float lit = !world.open         ? 0.0f
                        : i == view.world   ? 1.0f
                        : i == view.pointed ? 0.72f
                                            : 0.42f + 0.1f * world.busy;
      gate.lit += (lit - gate.lit) * (1.0f - std::exp(-3.5f * seconds));
    }
  }
  for (auto& [name, gate] : gates_) {
    const float yaw = std::atan2(-gate.at.x, 40.0f) * 0.8f;
    const Vector3 at{gate.at.x, -kGateSunk * (1.0f - gate.risen), gate.at.z};
    props.push_back(
        {.model = &stones_, .at = at, .yaw = yaw, .reach = kGateReach});
    const float glow = gate.lit * gate.lit;
    props.push_back({.model = &core_,
                     .at = at,
                     .yaw = yaw,
                     .color = Shade(gate.light, 0.12f + 0.88f * glow),
                     .glow = 1.5f * glow,
                     .reach = kGateReach});
    if (along_ > 1.8f) {
      continue;
    }
    const float shine = 1.7f * gate.lit * gate.risen;
    const Vector4 light = ColorNormalize(gate.light);
    for (const float side : {-1.7f, 1.7f}) {
      lamps.push_back(
          {.at = {gate.at.x, at.y + 2.6f, gate.at.z + side},
           .color = {shine * light.x, shine * light.y, shine * light.z},
           .reach = 9.0f});
    }
  }
  renderer_.set_props(std::move(props));
  const float flicker = 1.0f + 0.05f * std::sin(clock_ * 7.3f) +
                        0.04f * std::sin(clock_ * 12.7f + 1.0f);
  if (along_ > 1.3f) {
    // On who's picked and the newcomer, from over the camera's shoulder.
    lamps.push_back(
        {.at = {kStepIn * picked_x_ + 0.9f, kFloor + 2.5f,
                kLine + kForward + 2.1f},
         .color = {1.9f * flicker, 1.45f * flicker, 1.05f * flicker},
         .reach = 4.4f});
    lamps.push_back(
        {.at = {kNewcomer.x - 1.2f, kFloor + 2.4f, kNewcomer.z + 3.0f},
         .color = {1.8f * flicker, 1.4f * flicker, 1.05f * flicker},
         .reach = 6.0f});
  }
  renderer_.set_lamps(std::move(lamps));
}

bool LoginScene::Rides(const Figure& figure) const {
  return std::ranges::any_of(figure.wearing, [this](uint32_t item) {
    const auto found = items_.by_id.find(item);
    return found != items_.by_id.end() && found->second.has_mount();
  });
}

void LoginScene::Stand(Figure figure, Vector3 to, float yaw, float wait,
                       float seconds) {
  const auto [entry, added] = standing_.try_emplace(figure.id);
  Standing& there = entry->second;
  if (added) {
    there.at = to;
    there.yaw = yaw;
    there.wait = wait;
    there.figure.to_time = 3.7f * Unit(3, static_cast<int>(figure.id), 1);
  }
  there.wait -= seconds;
  if (there.wait <= 0.0f) {
    there.formed = std::min(there.formed + seconds / kFormTime, 1.0f);
  }
  const float gap = std::hypot(to.x - there.at.x, to.z - there.at.z);
  const bool walking = gap > 0.03f;
  const float pace = kStroll * std::min(1.0f, 0.25f + gap / 0.35f);
  const float step = gap > 0.0f ? std::min(pace * seconds / gap, 1.0f) : 0.0f;
  there.at.x += (to.x - there.at.x) * step;
  there.at.z += (to.z - there.at.z) * step;
  there.yaw = TurnToward(there.yaw, yaw, 5.0f * seconds);
  const Figure& was = there.figure;
  figure.from = was.from;
  figure.to = was.to;
  figure.from_time = was.from_time + seconds;
  // Someone who steps back walks backwards, still facing the fire.
  figure.to_time =
      was.to_time + (walking && to.z < there.at.z ? -seconds : seconds);
  figure.blend = std::min(was.blend + seconds / Animator::kBlendTime, 1.0f);
  const protocol::Motion motion =
      walking ? protocol::MOTION_WALK : protocol::MOTION_IDLE;
  if (motion != figure.to) {
    figure.from = figure.to;
    figure.from_time = figure.to_time;
    figure.to = motion;
    // Far from 0, for the steps back.
    figure.to_time = walking ? 60.0f : 0.0f;
    figure.blend = 0.0f;
  }
  figure.position = {there.at.x, terrain_.Height(there.at.x, there.at.z),
                     there.at.z};
  figure.yaw = there.yaw;
  figure.riding = Rides(figure);
  figure.dissolve = 1.0f - Smooth(there.formed);
  there.figure = std::move(figure);
}

void LoginScene::MoveCharacters(const LoginView& view, float seconds) {
  const bool camp = view.place == LoginView::Place::kCamp ||
                    view.place == LoginView::Place::kNew;
  std::vector<uint32_t> here;
  if (camp) {
    const int count = static_cast<int>(view.characters.size());
    for (int i = 0; i < count; ++i) {
      const Figure& each = view.characters[i];
      const float place =
          static_cast<float>(i) - 0.5f * static_cast<float>(count - 1);
      const bool picked =
          each.id == view.picked && view.place == LoginView::Place::kCamp;
      Vector3 to{kApart * place, 0.0f, kLine + 0.22f * place * place};
      if (picked) {
        to.x *= kStepIn;
        to.z += kForward;
      }
      const float yaw = -0.16f * place + (Rides(each) ? 0.75f : 0.0f) +
                        (picked ? view.turn : 0.0f);
      Stand(each, to, yaw, 0.9f + 0.28f * static_cast<float>(i), seconds);
      here.push_back(each.id);
    }
  }
  if (view.place == LoginView::Place::kNew && view.draft) {
    Figure draft = *view.draft;
    draft.id = kDraft;
    Stand(draft, kNewcomer, -0.35f + view.turn, 0.35f, seconds);
    here.push_back(kDraft);
  }
  for (auto& [id, there] : standing_) {
    if (std::ranges::find(here, id) == here.end()) {
      there.formed = std::min(there.formed, 0.99f) - seconds;
      there.figure.to_time += seconds;
      there.figure.dissolve = 1.0f - Smooth(there.formed);
    }
  }
  std::erase_if(standing_, [&](const auto& entry) {
    return entry.second.formed <= 0.0f &&
           std::ranges::find(here, entry.first) == here.end();
  });
  std::vector<Figure> figures;
  for (const auto& [id, there] : standing_) {
    figures.push_back(there.figure);
  }
  renderer_.set_figures(std::move(figures));
}

LoginScene::Pose LoginScene::PoseAt(float along) const {
  struct Knot {
    float along;
    Pose pose;
  };
  // A narrow window has room for who's picked alone.
  const float narrow = Smooth((1.5f - aspect_) / 0.6f);
  const float upright = Smooth((1.15f - aspect_) / 0.3f);
  const std::array<Knot, 7> knots = {{
      {0.0f, {{0.0f, 7.0f, 90.0f}, {0.0f, 19.0f, 0.0f}, 40.0f}},
      {1.0f,
       {{row_x_ * 0.96f, 4.4f, kGateRow + 21.0f},
        {row_x_, 5.0f, kGateRow},
        41.0f}},
      // Straight through the gate, and round to the fire after it.
      {1.3f,
       {{gate_x_, 3.4f, gate_z_ + 7.5f}, {gate_x_, 3.3f, gate_z_}, 46.0f}},
      {1.5f,
       {{0.98f * gate_x_, 3.3f, gate_z_},
        {0.72f * gate_x_, 3.0f, gate_z_ - 7.5f},
        48.0f}},
      {2.0f,
       {{Lerp(0.3f, kStepIn, narrow) * picked_x_, kFloor + 1.35f,
         kLine + back_},
        {Lerp(0.36f, kStepIn, narrow) * picked_x_, kFloor + 0.62f, kLine},
        38.0f}},
      // Out round whoever stands at that end of the line.
      {2.5f,
       {{3.9f, kFloor + 1.7f, 4.6f}, {4.6f, kFloor + 1.0f, kLine}, 36.0f}},
      {3.0f,
       {{kNewcomer.x - 1.2f, kFloor + 1.5f,
         kNewcomer.z + 5.2f + 1.7f * upright},
        {kNewcomer.x, kFloor + 1.05f, kNewcomer.z},
        32.0f}},
  }};
  std::size_t k = 0;
  while (k + 2 < knots.size() && along > knots[k + 1].along) {
    ++k;
  }
  // The slope at a knot between its neighbors, level at the ends.
  const auto slope = [&](std::size_t i, auto part) {
    if (i == 0 || i + 1 == knots.size()) {
      return 0.0f;
    }
    return (part(knots[i + 1].pose) - part(knots[i - 1].pose)) /
           (knots[i + 1].along - knots[i - 1].along);
  };
  const float wide = knots[k + 1].along - knots[k].along;
  const float t = std::clamp((along - knots[k].along) / wide, 0.0f, 1.0f);
  const auto curve = [&](auto part) {
    const float a = part(knots[k].pose);
    const float b = part(knots[k + 1].pose);
    const float t2 = t * t;
    const float t3 = t2 * t;
    return a * (2.0f * t3 - 3.0f * t2 + 1.0f) +
           wide * slope(k, part) * (t3 - 2.0f * t2 + t) +
           b * (3.0f * t2 - 2.0f * t3) + wide * slope(k + 1, part) * (t3 - t2);
  };
  return {.at = {curve([](const Pose& p) { return p.at.x; }),
                 curve([](const Pose& p) { return p.at.y; }),
                 curve([](const Pose& p) { return p.at.z; })},
          .look = {curve([](const Pose& p) { return p.look.x; }),
                   curve([](const Pose& p) { return p.look.y; }),
                   curve([](const Pose& p) { return p.look.z; })},
          .fovy = curve([](const Pose& p) { return p.fovy; })};
}

void LoginScene::MoveCamera(const LoginView& view, float seconds,
                            float aspect) {
  float gate_x = 0.0f;
  if (view.world >= 0 && view.world < static_cast<int>(view.worlds.size())) {
    const auto gate = gates_.find(view.worlds[view.world].name);
    if (gate != gates_.end()) {
      gate_x = gate->second.at.x;
      gate_z_ = gate->second.at.z;
    }
  }
  // As far along the row as shows the most gates, with the one picked.
  constexpr float kSeen = 7.4f;
  const float fits = std::max(kSeen * aspect - 4.4f, 0.0f);
  const float ends =
      0.5f * kGatesApart *
      std::max(static_cast<float>(view.worlds.size()) - 1.0f, 0.0f);
  const float slack = std::max(ends - fits, 0.0f);
  float row_x = std::clamp(gate_x, -slack, slack) +
                (fits > 0.0f ? 0.12f : 0.0f) *
                    std::clamp(gate_x, -kGatesApart, kGatesApart);
  // To the fire while there's nobody.
  float picked_x = view.characters.empty() ? kFire.x / 0.36f : 0.0f;
  for (std::size_t i = 0; i < view.characters.size(); ++i) {
    if (view.characters[i].id == view.picked) {
      picked_x =
          kApart * (static_cast<float>(i) -
                    0.5f * static_cast<float>(view.characters.size() - 1));
    }
  }
  const auto many =
      static_cast<float>(std::clamp<std::size_t>(view.characters.size(), 2, 4));
  // A rider's head is higher up, and the fire nearer than the line.
  const bool rider = std::ranges::any_of(
      view.characters, [this](const Figure& each) { return Rides(each); });
  const float back = 4.9f + 0.65f * many + (rider ? 0.5f : 0.0f) +
                     (view.characters.empty() ? 1.6f : 0.0f);
  if (back_ == 0.0f) {
    back_ = back_leading_ = back;
  }
  Follow(back_, back_leading_, back, 1.6f, seconds);
  if (view.place == LoginView::Place::kShore) {
    gate_x = 0.0f;
    row_x = 0.0f;
  }
  Follow(row_x_, row_leading_, row_x, 3.0f, seconds);
  Follow(gate_x_, gate_leading_, gate_x, 3.0f, seconds);
  Follow(picked_x_, picked_leading_, picked_x, 2.6f, seconds);
  Follow(along_, leading_, static_cast<float>(view.place), 1.65f, seconds);
  pushed_ = Toward(pushed_, view.entering ? 1.0f : 0.0f, seconds / 1.4f);

  Pose pose = PoseAt(along_);
  const float far = Vector3Distance(pose.at, pose.look);
  const float drift = 0.006f * std::min(far, 40.0f);
  pose.at.x += drift * std::sin(clock_ * 0.31f);
  pose.at.y += 0.6f * drift * std::sin(clock_ * 0.23f + 1.3f);
  const float push = pushed_ * pushed_ * (3.0f - 2.0f * pushed_);
  pose.at = Vector3Lerp(pose.at, pose.look, 0.3f * push);
  // Aside for the choices, which are on the right or on a tall screen below.
  const float aside = Smooth(along_ - 2.0f);
  const float tall = 2.0f * far * std::tan(pose.fovy * DEG2RAD / 2.0f);
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(
      Vector3Subtract(pose.look, pose.at), {0.0f, 1.0f, 0.0f}));
  const Vector3 shift = aspect > 1.0f
                            ? Vector3Scale(right, 0.12f * tall * aspect * aside)
                            : Vector3{0.0f, -0.24f * tall * aside, 0.0f};
  pose.at = Vector3Add(pose.at, aspect > 1.0f ? shift : Vector3{});
  pose.look = Vector3Add(pose.look, shift);
  camera_ = {.position = pose.at,
             .target = pose.look,
             .up = {0.0f, 1.0f, 0.0f},
             .fovy = pose.fovy,
             .projection = CAMERA_PERSPECTIVE};
  renderer_.set_camera(camera_);
}

void LoginScene::Locate(const LoginView& view, float width, float height) {
  const Matrix seen = MatrixMultiply(
      GetCameraMatrix(camera_),
      MatrixPerspective(camera_.fovy * DEG2RAD, width / std::max(height, 1.0f),
                        0.1, 1000.0));
  const Sides sides = SidesOf(camera_);
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
  const auto spot = [&](Vector3 foot, float tall, float half, float shown) {
    const auto place = [&](Vector3 p) {
      const Quaternion q = QuaternionTransform({p.x, p.y, p.z, 1.0f}, seen);
      const float w = std::max(q.w, 0.01f);
      return Vector2{(q.x / w + 1.0f) * 0.5f * width,
                     (1.0f - q.y / w) * 0.5f * height};
    };
    LoginSpot at{.top = place({foot.x, foot.y + tall, foot.z}),
                 .foot = place(foot)};
    at.half = std::abs(
        place(Vector3Add(foot, Vector3Scale(sides.right, half))).x - at.foot.x);
    const bool in_front =
        Vector3DotProduct(Vector3Subtract(foot, camera_.position), ahead) >
        1.0f;
    at.shown = in_front ? shown : 0.0f;
    return at;
  };
  // Within a third of the way, which leaves the picture clean in between.
  const auto near = [this](LoginView::Place place) {
    return Smooth(1.0f - std::abs(along_ - static_cast<float>(place)) / 0.33f);
  };
  spots_ = {};
  for (const LoginView::World& world : view.worlds) {
    const auto gate = gates_.find(world.name);
    if (gate == gates_.end()) {
      spots_.worlds.emplace_back();
      continue;
    }
    spots_.worlds.push_back(spot(
        {gate->second.at.x, kArchSteps, gate->second.at.z},
        arch_.top() - kArchSteps + arch_.thick + 0.3f, arch_.half + arch_.thick,
        near(LoginView::Place::kGates) *
            Smooth((gate->second.risen - 0.6f) / 0.35f)));
  }
  for (const Figure& figure : view.characters) {
    const auto there = standing_.find(figure.id);
    if (there == standing_.end()) {
      spots_.characters.emplace_back();
      continue;
    }
    const float tall = there->second.figure.riding ? 2.9f : 1.95f;
    spots_.characters.push_back(
        spot(there->second.figure.position, tall, 0.55f,
             near(LoginView::Place::kCamp) * there->second.formed));
  }
}

void LoginScene::DrawMist() const {
  struct Bank {
    Vector3 at;
    float wide;
    float tall;
    float alpha;
  };
  static constexpr std::array<Bank, 18> kBanks = {{
      {{-60.0f, 9.0f, -70.0f}, 60.0f, 14.0f, 0.50f},
      {{70.0f, 8.0f, -80.0f}, 60.0f, 13.0f, 0.50f},
      {{10.0f, 6.0f, -62.0f}, 55.0f, 9.0f, 0.45f},
      {{-34.0f, 4.0f, -28.0f}, 26.0f, 6.0f, 0.34f},
      {{34.0f, 4.0f, -30.0f}, 26.0f, 6.0f, 0.34f},
      {{0.0f, 3.0f, -26.0f}, 30.0f, 4.5f, 0.34f},
      {{-26.0f, 2.8f, 6.0f}, 15.0f, 4.0f, 0.28f},
      {{27.0f, 2.6f, 2.0f}, 15.0f, 4.0f, 0.28f},
      {{-13.0f, 2.0f, 24.0f}, 13.0f, 3.2f, 0.24f},
      {{12.0f, 2.0f, 26.0f}, 14.0f, 3.2f, 0.24f},
      {{0.0f, 2.2f, 12.5f}, 14.0f, 2.8f, 0.20f},
      {{-18.0f, 3.0f, 44.0f}, 17.0f, 4.4f, 0.30f},
      {{17.0f, 3.2f, 42.0f}, 18.0f, 4.4f, 0.30f},
      {{2.0f, 2.4f, 52.0f}, 16.0f, 3.6f, 0.24f},
      {{-9.0f, 1.8f, 66.0f}, 12.0f, 2.8f, 0.24f},
      {{11.0f, 1.8f, 68.0f}, 12.0f, 2.8f, 0.24f},
      {{-7.0f, 1.2f, -8.0f}, 7.0f, 1.4f, 0.20f},
      {{7.0f, 1.2f, -9.0f}, 7.0f, 1.4f, 0.20f},
  }};
  constexpr Color kWarm{116, 74, 70, 255};
  const Sides sides = SidesOf(camera_);
  Use(shader_, kMist, 1.0f);
  rlBegin(RL_TRIANGLES);
  int number = 0;
  for (const Bank& bank : kBanks) {
    ++number;
    Vector3 at = bank.at;
    at.x += 0.12f * bank.wide *
            std::sin(clock_ * 0.05f + 1.7f * static_cast<float>(number));
    Card(at, Vector3Scale(sides.right, bank.wide), {0.0f, bank.tall, 0.0f},
         WithAlpha(kWarm, bank.alpha), number);
  }
  // The smoke over the crater, lit from under it.
  constexpr int kPuffs = 14;
  const float top = 0.80f * volcano_.height;
  for (int i = 0; i < kPuffs; ++i) {
    const float age =
        std::fmod(clock_ * 0.012f + static_cast<float>(i) / kPuffs, 1.0f);
    const float size = 9.0f + 34.0f * age;
    const Vector3 at{
        volcano_.x + 46.0f * age * age + 5.0f * (Unit(8, i, 1) - 0.5f),
        top + 62.0f * std::pow(age, 0.8f), volcano_.z - 2.0f};
    const Color smoke =
        ColorLerp(Color{236, 132, 66, 255}, Color{52, 44, 58, 255},
                  std::min(1.0f, 2.6f * age));
    Card(at, Vector3Scale(sides.right, size), Vector3Scale(sides.up, size),
         WithAlpha(smoke,
                   0.75f * Smooth(age / 0.08f) * Smooth((1.0f - age) / 0.6f)),
         40 + i);
  }
  rlEnd();
}

void LoginScene::DrawGates() const {
  static const std::vector<Vector2> kRim = ArchRim(arch_, 12);
  const float middle_y = kArchSteps + 0.52f * (arch_.top() - kArchSteps);
  for (const auto& [name, gate] : gates_) {
    if (gate.lit <= 0.01f || gate.risen <= 0.01f) {
      continue;
    }
    const float down = kGateSunk * (1.0f - gate.risen);
    const Vector3 middle{gate.at.x, middle_y - down, gate.at.z};
    const float yaw = std::atan2(-gate.at.x, 40.0f) * 0.8f;
    const auto at = [&](Vector2 rim) {
      return Vector3{gate.at.x + rim.x * std::cos(yaw), rim.y - down,
                     gate.at.z - rim.x * std::sin(yaw)};
    };
    Use(shader_, kGate, 0.42f + 0.4f * gate.lit);
    const Color pale = ColorLerp(gate.light, WHITE, 0.45f);
    const Vector4 light = ColorNormalize(pale);
    Set(shader_, "middle", &middle, SHADER_UNIFORM_VEC3);
    Set(shader_, "light", &light, SHADER_UNIFORM_VEC3);
    const Color color = WithAlpha(gate.light, 1.0f);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    for (std::size_t k = 0; k + 1 < kRim.size(); ++k) {
      Corner(middle, 1.0f, 0.0f);
      Corner(at(kRim[k]), 0.0f, 0.0f);
      Corner(at(kRim[k + 1]), 0.0f, 0.0f);
    }
    // The step closes it at the bottom.
    Corner(middle, 1.0f, 0.0f);
    Corner(at(kRim.back()), 0.0f, 0.0f);
    Corner(at(kRim.front()), 0.0f, 0.0f);
    rlEnd();
  }
}

void LoginScene::DrawEmbers() const {
  constexpr int kEmbers = 420;
  constexpr Vector3 kBox{76.0f, 30.0f, 76.0f};
  const Sides sides = SidesOf(camera_);
  Use(shader_, kGlow, 1.8f);
  rlBegin(RL_TRIANGLES);
  const auto wrap = [](float value, float size) {
    return value - size * std::floor(value / size);
  };
  for (int i = 0; i < kEmbers; ++i) {
    const auto roll = [i](int die) { return Unit(91, i, die); };
    const float phase = kTurn * roll(4);
    const float x = kBox.x * roll(0) + 0.35f * clock_ +
                    0.9f * std::sin(0.4f * clock_ + phase);
    const float y = kBox.y * roll(1) + (0.5f + 0.8f * roll(5)) * clock_;
    const float z = kBox.z * roll(2) + 0.7f * std::sin(0.33f * clock_ + phase);
    const Vector3 middle = Vector3Add(
        camera_.position, Vector3Scale(Vector3Normalize(Vector3Subtract(
                                           camera_.target, camera_.position)),
                                       0.45f * kBox.x));
    const Vector3 at{
        middle.x - kBox.x / 2.0f + wrap(x - middle.x + kBox.x / 2.0f, kBox.x),
        wrap(y, kBox.y),
        middle.z - kBox.z / 2.0f + wrap(z - middle.z + kBox.z / 2.0f, kBox.z)};
    const float near = Vector3Distance(at, camera_.position);
    const float fade = Smooth((near - 3.0f) / 6.0f) * Smooth(at.y / 1.5f) *
                       Smooth((kBox.y - at.y) / 14.0f);
    const float twinkle =
        0.65f + 0.35f * std::sin(clock_ * (1.4f + 2.0f * roll(6)) + phase);
    const float size = 0.05f + 0.08f * roll(3) * roll(3);
    const Color color =
        ColorLerp(Color{255, 96, 30, 255}, Color{255, 196, 110, 255}, roll(7));
    Card(at, Vector3Scale(sides.right, size), Vector3Scale(sides.up, size),
         WithAlpha(color, fade * twinkle), 1);
  }
  rlEnd();
  // Light on the lava at each gate's feet, and round the crater.
  Use(shader_, kGlow, 1.0f);
  rlBegin(RL_TRIANGLES);
  for (const auto& [name, gate] : gates_) {
    const float strong = gate.lit * Smooth(2.0f * gate.risen - 1.0f);
    const float breath = 1.0f + 0.06f * std::sin(clock_ * 0.9f + gate.at.x);
    Card({gate.at.x, 3.4f, gate.at.z}, Vector3Scale(sides.right, 6.5f),
         Vector3Scale(sides.up, 6.5f),
         WithAlpha(gate.light, 0.12f * strong * breath), 1);
    Card({gate.at.x, 0.45f, gate.at.z + 3.6f}, {6.0f, 0.0f, 0.0f},
         {0.0f, 0.0f, -5.0f}, WithAlpha(gate.light, 0.3f * strong * breath), 1);
  }
  Card({volcano_.x, 0.76f * volcano_.height, volcano_.z},
       Vector3Scale(sides.right, 34.0f), Vector3Scale(sides.up, 24.0f),
       WithAlpha({255, 136, 62, 255}, 0.26f + 0.03f * std::sin(clock_ * 0.7f)),
       1);
  rlEnd();
}

Atmosphere LoginScene::ShaftLight() const {
  Atmosphere atmosphere = renderer_.atmosphere();
  const float share = Smooth(2.0f - along_);
  for (float& part : atmosphere.sunlight) {
    part *= share;
  }
  return atmosphere;
}

void LoginScene::Draw() const {
  const Atmosphere& atmosphere = renderer_.atmosphere();
  Set(shader_, "seconds", &clock_, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  BeginMode3D(camera_);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  Use(shader_, kLava, 3.0f);
  BeginBlendMode(BLEND_ALPHA);
  DrawModel(runs_, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  BeginShaderMode(shader_);
  DrawMist();
  DrawGates();
  rlDrawRenderBatchActive();
  BeginBlendMode(BLEND_ADDITIVE);
  DrawEmbers();
  EndShaderMode();
  EndBlendMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
  EndMode3D();
}

}  // namespace nanommo
