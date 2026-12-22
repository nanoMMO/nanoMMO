#include "client/render/login_scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <optional>
#include <span>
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

// Fewer on a phone and in a browser, which draw them on a slower CPU.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
constexpr bool kFewer = true;
#else
constexpr bool kFewer = false;
#endif
constexpr int kSparks = kFewer ? 120 : 420;
constexpr int kEmbers = kFewer ? 180 : 420;
constexpr int kNearEmbers = kFewer ? 5 : 13;

// In seconds, for the emote by name to be held from.
constexpr float kSatDown = 1.0f;
constexpr const char* kSitting = "sit";

// In seconds, for a gate's runes to light, and for the ring of light after.
constexpr float kWaking = 1.5f;
constexpr float kRinging = 0.9f;

// Where bombs land by the place the camera is in, clear of the cliffs.
constexpr std::array<Vector3, 9> kOffShore = {{{11.0f, 0.0f, 55.0f},
                                               {-11.0f, 0.0f, 47.0f},
                                               {4.0f, 0.0f, 62.0f},
                                               {17.0f, 0.0f, 38.0f},
                                               {-17.0f, 0.0f, 36.0f},
                                               {22.0f, 0.0f, 26.0f},
                                               {-24.0f, 0.0f, 5.0f},
                                               {26.0f, 0.0f, -6.0f},
                                               {-3.0f, 0.0f, 30.0f}}};
constexpr std::array<Vector3, 6> kBehindGates = {{{-26.0f, 0.0f, -8.0f},
                                                  {24.0f, 0.0f, -14.0f},
                                                  {-22.0f, 0.0f, -34.0f},
                                                  {22.0f, 0.0f, -36.0f},
                                                  {19.0f, 0.0f, 5.0f},
                                                  {-20.0f, 0.0f, 8.0f}}};
constexpr std::array<Vector3, 5> kBehindCamp = {{{-14.0f, 0.0f, -30.0f},
                                                 {3.0f, 0.0f, -36.0f},
                                                 {15.0f, 0.0f, -27.0f},
                                                 {-24.0f, 0.0f, -44.0f},
                                                 {26.0f, 0.0f, -48.0f}}};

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

// A gate's, a little toward the middle of the row.
float YawOf(Vector3 gate) { return std::atan2(-gate.x, 40.0f) * 0.8f; }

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

enum Kind : int {
  kMist = 0,
  kGlow = 1,
  kLava = 2,
  kRune = 3,
  kRush = 4,
  kDisc = 5
};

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

struct Bead {
  Vector3 at;
  float half;
  Color color;
};

// A line of light through the beads, turned to the camera.
void Strand(std::span<const Bead> beads, Vector3 eye) {
  const auto side = [&](std::size_t k) {
    const Vector3 way =
        Vector3Subtract(beads[std::min(k + 1, beads.size() - 1)].at,
                        beads[k > 0 ? k - 1 : 0].at);
    const Vector3 across =
        Vector3CrossProduct(way, Vector3Subtract(eye, beads[k].at));
    return Vector3Scale(Vector3Normalize(across), beads[k].half);
  };
  const auto corner = [&](std::size_t k, Vector3 out, float u) {
    const Color& c = beads[k].color;
    rlColor4ub(c.r, c.g, c.b, c.a);
    Corner(Vector3Add(beads[k].at, out), u, 0.5f);
  };
  constexpr float kLeft = 0.002f;
  constexpr float kRight = 0.998f;
  for (std::size_t k = 0; k + 1 < beads.size(); ++k) {
    const Vector3 here = side(k);
    const Vector3 next = side(k + 1);
    corner(k, Vector3Negate(here), kLeft);
    corner(k, here, kRight);
    corner(k + 1, next, kRight);
    corner(k, Vector3Negate(here), kLeft);
    corner(k + 1, next, kRight);
    corner(k + 1, Vector3Negate(next), kLeft);
  }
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
      eruption_(volcano_, kSparks, 21),
      shader_(LoadGlslFiles("login.vert", "login.frag")),
      gate_shader_(LoadGlslFiles("login.vert", "gate.frag")),
      plume_shader_(LoadGlslFiles("login.vert", "plume.frag")) {
  for (const auto& [id, emote] : content.emotes) {
    if (emote.name() == kSitting) {
      sit_ = id;
    }
  }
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
      {on_ground(kFire, 0.0f), on_ground(kBowl, kBrazier - 0.12f)}, 0.34f);
  renderer_.set_finish([this](Atmosphere& atmosphere) { Light(atmosphere); });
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
  UnloadShader(gate_shader_);
  UnloadShader(plume_shader_);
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
  jolts_ = view.jolts;
  MoveFire(view, seconds);
  MoveGates(view, seconds);
  MoveCharacters(view, seconds);
  MoveCamera(view, seconds, aspect_);
  renderer_.Animate(seconds);
  Locate(view, width, height);
}

void LoginScene::MoveFire(const LoginView& view, float seconds) {
  using Place = LoginView::Place;
  if (was_ == Place::kShore && view.place == Place::kGates) {
    eruption_.Surge(1.0f);
  }
  // The campfire's or the brazier's, by which of them is in view.
  const auto flare = [&](std::size_t fire) {
    flare_ = 1.0f;
    flared_at_ = clock_;
    flares_ = renderer_.campfires()[fire];
  };
  if (view.entering && !was_entering_) {
    eruption_.Surge(0.7f);
    flare(0);
  }
  if (view.refused != refused_) {
    dimmed_ = 1.0f;
  }
  if (view.typed != typed_) {
    stirred_ = std::min(stirred_ + 0.3f, 1.0f);
  }
  if (view.place == Place::kCamp && view.picked != was_picked_) {
    flare(0);
  }
  if (view.place == Place::kNew && view.restyled != restyled_) {
    flare(1);
  }
  was_ = view.place;
  was_entering_ = view.entering;
  was_picked_ = view.picked;
  refused_ = view.refused;
  typed_ = view.typed;
  restyled_ = view.restyled;
  stirred_ *= std::exp(-1.8f * seconds);
  flare_ *= std::exp(-1.3f * seconds);
  dimmed_ = std::max(dimmed_ - seconds / 1.3f, 0.0f);

  const std::span<const Vector3> places =
      along_ < 0.4f   ? std::span<const Vector3>(kOffShore)
      : along_ < 1.4f ? std::span<const Vector3>(kBehindGates)
                      : std::span<const Vector3>(kBehindCamp);
  eruption_.Update(seconds, places);

  const float waiting =
      view.asking ? 0.22f + 0.16f * std::sin(clock_ * 5.0f) : 0.0f;
  // Sways round its own.
  const float to = (1.0f + 0.10f * std::sin(clock_ * 0.6f) + waiting +
                    0.12f * stirred_ + 0.75f * eruption_.strength()) *
                   (1.0f - 0.72f * Smooth(1.6f * dimmed_));
  glow_ += (to - glow_) * (1.0f - std::exp(-9.0f * seconds));
  renderer_.set_lava_glow(glow_);
}

void LoginScene::Light(Atmosphere& atmosphere) const {
  Dusk(atmosphere);
  for (float& part : atmosphere.sea_glow) {
    part *= glow_;
  }
  const float flash = 0.5f * jolts_ * eruption_.flash();
  constexpr std::array<float, 3> kFlash = {0.20f, 0.20f, 0.34f};
  for (std::size_t i = 0; i < kFlash.size(); ++i) {
    atmosphere.ambient[i] += flash * kFlash[i];
    atmosphere.sky[i] += 0.22f * flash * kFlash[i];
    atmosphere.zenith[i] += 0.16f * flash * kFlash[i];
  }
}

std::vector<PointLight> LoginScene::FireLights() const {
  std::vector<PointLight> lamps;
  const float flicker = 1.0f + 0.05f * std::sin(clock_ * 7.3f) +
                        0.04f * std::sin(clock_ * 12.7f + 1.0f);
  if (along_ > 1.3f) {
    const float flare = flicker * (0.6f + 2.0f * flare_);
    // On who's picked and the newcomer, from over the camera's shoulder.
    lamps.push_back(
        {.at = {kStepIn * picked_x_ - 0.9f, kFloor + 2.2f,
                kLine + kForward + 2.3f},
         .color = {1.7f * flicker, 1.38f * flicker, 1.05f * flicker},
         .reach = 4.8f});
    const float new_light = flicker * (1.0f + 0.25f * flare_);
    lamps.push_back(
        {.at = {kNewcomer.x - 1.2f, kFloor + 2.4f, kNewcomer.z + 3.0f},
         .color = {1.8f * new_light, 1.40f * new_light, 1.02f * new_light},
         .reach = 6.0f});
    // The campfire's own comes from the renderer, and this one as it flares.
    lamps.push_back({.at = {kFire.x + 0.2f, kFloor + 1.1f, kFire.z - 0.1f},
                     .color = {0.34f * flare, 0.20f * flare, 0.10f * flare},
                     .reach = 10.0f});
    // From the lava behind, along everyone's edges.
    lamps.push_back({.at = {0.6f, kFloor + 3.2f, kLine - 4.2f},
                     .color = {0.85f * glow_, 0.34f * glow_, 0.16f * glow_},
                     .reach = 8.0f});
  }
  for (const Eruption::Splash& splash : eruption_.splashes()) {
    const float left = 1.0f - splash.since / Eruption::kSplash;
    const float bright = 5.0f * left * left * splash.size;
    lamps.push_back({.at = {splash.at.x, 2.6f, splash.at.z},
                     .color = {bright, 0.42f * bright, 0.12f * bright},
                     .reach = 17.0f});
  }
  for (const Eruption::Thrown& bomb : eruption_.bombs()) {
    const Vector3 at = bomb.At(bomb.since);
    if (at.y < 24.0f) {
      lamps.push_back({.at = at, .color = {2.2f, 0.9f, 0.3f}, .reach = 16.0f});
    }
  }
  if (const float flash = jolts_ * eruption_.flash(); flash > 0.02f) {
    const Vector3 at = eruption_.bolts().back().middle;
    lamps.push_back({.at = {at.x, at.y - 8.0f, at.z + 34.0f},
                     .color = {1.5f * flash, 1.5f * flash, 2.4f * flash},
                     .reach = 130.0f});
  }
  return lamps;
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
      gate.woken = Toward(gate.woken, 0.0f, 2.0f * seconds);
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
        gate.vista = &VistaOf(world.name);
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
      const bool wakes = world.open && i == view.world && gate.risen > 0.7f;
      const float before = gate.woken;
      gate.woken = Toward(gate.woken, wakes ? 1.0f : 0.0f,
                          seconds * (wakes ? 1.0f / kWaking : 1.6f));
      if (before < 1.0f && gate.woken >= 1.0f) {
        gate.ring = 0.0f;
      }
      gate.ring = std::min(gate.ring + seconds / kRinging, 1.0f);
      const float open = !world.open          ? 0.0f
                         : gate.woken >= 1.0f ? 1.0f
                         : i == view.pointed  ? 0.62f
                                              : 0.40f;
      gate.open += (open - gate.open) * (1.0f - std::exp(-3.0f * seconds));
    }
  }
  for (auto& [name, gate] : gates_) {
    const float yaw = YawOf(gate.at);
    const Vector3 at{gate.at.x, -kGateSunk * (1.0f - gate.risen), gate.at.z};
    props.push_back(
        {.model = &stones_, .at = at, .yaw = yaw, .reach = kGateReach});
    const float glow = gate.lit * gate.lit;
    props.push_back({.model = &core_,
                     .at = at,
                     .yaw = yaw,
                     .color = Shade(gate.vista->light, 0.12f + 0.88f * glow),
                     .glow = 1.5f * glow,
                     .reach = kGateReach});
    if (along_ > 1.8f) {
      continue;
    }
    const float shine =
        (1.7f + 1.6f * (1.0f - gate.ring) * gate.woken) * gate.lit * gate.risen;
    const Vector4 light = ColorNormalize(gate.vista->light);
    for (const float side : {-1.7f, 1.7f}) {
      lamps.push_back(
          {.at = {gate.at.x, at.y + 2.6f, gate.at.z + side},
           .color = {shine * light.x, shine * light.y, shine * light.z},
           .reach = 9.0f});
    }
  }
  renderer_.set_props(std::move(props));
  std::ranges::move(FireLights(), std::back_inserter(lamps));
  renderer_.set_lamps(std::move(lamps));
}

bool LoginScene::Rides(const Figure& figure) const {
  return std::ranges::any_of(figure.wearing, [this](uint32_t item) {
    const auto found = items_.by_id.find(item);
    return found != items_.by_id.end() && found->second.has_mount();
  });
}

void LoginScene::Stand(Figure figure, const Stance& stance, float seconds) {
  const Vector3 to = stance.to;
  const auto [entry, added] = standing_.try_emplace(figure.id);
  Standing& there = entry->second;
  figure.riding = Rides(figure);
  const bool sits = stance.sits && sit_ != 0 && !figure.riding;
  if (added) {
    there.at = to;
    there.yaw = stance.yaw;
    there.wait = stance.wait;
    there.seated = sits ? kSatDown : 0.0f;
    there.figure.to_time =
        there.seated + 3.7f * Unit(3, static_cast<int>(figure.id), 1);
  }
  there.wait -= seconds;
  if (there.wait <= 0.0f) {
    there.formed = std::min(there.formed + seconds / kFormTime, 1.0f);
  }
  const float gap = std::hypot(to.x - there.at.x, to.z - there.at.z);
  const bool walking = gap > 0.03f && there.seated <= 0.0f;
  if (walking) {
    const float pace = kStroll * std::min(1.0f, 0.25f + gap / 0.35f);
    const float step = std::min(pace * seconds / gap, 1.0f);
    there.at.x += (to.x - there.at.x) * step;
    there.at.z += (to.z - there.at.z) * step;
  }
  there.yaw = TurnToward(there.yaw, stance.yaw, 5.0f * seconds);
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
  const auto begin = [&](float time) {
    figure.from = figure.to;
    figure.from_time = figure.to_time;
    figure.to = motion;
    figure.to_time = time;
    figure.blend = 0.0f;
  };
  if (motion != figure.to) {
    // Far from 0, for the steps back.
    begin(walking ? 60.0f : 0.0f);
  } else if (!walking && sits && there.seated <= 0.0f) {
    begin(0.0f);
  } else if (!sits && there.seated >= kSatDown) {
    begin(kSatDown);
  }
  if (sits && !walking) {
    there.seated = std::min(there.seated + seconds, kSatDown);
  } else if (there.seated > 0.0f) {
    // The same moves the other way, back onto their feet.
    there.seated = std::max(there.seated - 1.25f * seconds, 0.0f);
    figure.to_time = there.seated;
  }
  figure.emote = there.seated > 0.0f ? sit_ : 0;
  figure.position = {there.at.x, terrain_.Height(there.at.x, there.at.z),
                     there.at.z};
  figure.yaw = there.yaw;
  figure.dissolve = 1.0f - Smooth(there.formed);
  there.figure = std::move(figure);
}

void LoginScene::MoveCharacters(const LoginView& view, float seconds) {
  const bool camp = view.place == LoginView::Place::kCamp ||
                    view.place == LoginView::Place::kNew;
  std::vector<uint32_t> here;
  if (camp) {
    const int count = static_cast<int>(view.characters.size());
    const auto place_of = [count](int i) {
      return static_cast<float>(i) - 0.5f * static_cast<float>(count - 1);
    };
    const auto who =
        std::ranges::find(view.characters, view.picked, &Figure::id);
    const float picked_x =
        who == view.characters.end()
            ? kFire.x
            : kStepIn * kApart *
                  place_of(static_cast<int>(who - view.characters.begin()));
    for (int i = 0; i < count; ++i) {
      const Figure& each = view.characters[i];
      const float place = place_of(i);
      const bool picked =
          each.id == view.picked && view.place == LoginView::Place::kCamp;
      Vector3 to{kApart * place, 0.0f, kLine + 0.22f * place * place};
      if (picked) {
        to.x *= kStepIn;
        to.z += kForward;
      } else {
        // Out from behind who's picked, and from each other's legs.
        to.x += std::clamp(to.x - picked_x, -0.5f, 0.5f);
      }
      // The rest look at who's picked, by way of the fire.
      const float toward = std::atan2(picked_x - to.x, 2.3f);
      const float yaw = picked ? view.turn - 0.16f * place
                               : std::lerp(-0.16f * place, toward, 0.6f);
      Stand(each,
            {.to = to,
             .yaw = yaw + (Rides(each) ? 0.75f : 0.0f),
             .sits = !picked,
             .wait = 0.9f + 0.28f * static_cast<float>(i)},
            seconds);
      here.push_back(each.id);
    }
  }
  if (view.place == LoginView::Place::kNew && view.draft) {
    Figure draft = *view.draft;
    draft.id = kDraft;
    Stand(draft, {.to = kNewcomer, .yaw = view.turn - 0.35f, .wait = 0.35f},
          seconds);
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
      {0.0f, {{0.0f, 7.0f, 90.0f}, {0.0f, 22.0f, 0.0f}, 40.0f}},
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
      // Low, for the crater over the newcomer's shoulder.
      {3.0f,
       {{kNewcomer.x - 1.2f, kFloor + 0.7f,
         kNewcomer.z + 5.2f + 1.7f * upright},
        {kNewcomer.x, kFloor + 1.32f, kNewcomer.z},
        36.0f}},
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
  const float was = along_;
  Follow(along_, leading_, static_cast<float>(view.place), 1.65f, seconds);
  // Where the curve crosses the gate.
  constexpr float kThrough = 1.5f;
  passed_ = passed_ || (was < kThrough) != (along_ < kThrough);
  Follow(lean_.x, leaning_.x, std::clamp(view.pointer.x, -1.0f, 1.0f), 5.0f,
         seconds);
  Follow(lean_.y, leaning_.y, std::clamp(view.pointer.y, -1.0f, 1.0f), 5.0f,
         seconds);
  pushed_ = Toward(pushed_, view.entering ? 1.0f : 0.0f, seconds / 1.4f);

  Pose pose = PoseAt(along_);
  const float far = Vector3Distance(pose.at, pose.look);
  const float drift = 0.006f * std::min(far, 40.0f);
  pose.at.x += drift * std::sin(clock_ * 0.31f);
  pose.at.y += 0.6f * drift * std::sin(clock_ * 0.23f + 1.3f);
  const Vector3 across = Vector3Normalize(Vector3CrossProduct(
      Vector3Subtract(pose.look, pose.at), {0.0f, 1.0f, 0.0f}));
  // Round what it looks at, which moves what's near against what's far.
  const float leans = 0.030f * std::min(far, 50.0f);
  pose.at = Vector3Add(pose.at, Vector3Scale(across, leans * lean_.x));
  pose.at.y = std::max(pose.at.y - 0.45f * leans * lean_.y, 1.2f);
  const float shaken = 0.0035f * far * jolts_ * eruption_.strength();
  pose.look.x += shaken * std::sin(clock_ * 31.0f);
  pose.look.y += shaken * std::sin(clock_ * 37.0f + 1.0f);
  rush_ = RushAt(pose.at.z);
  pose.fovy += 13.0f * rush_ * jolts_;
  const float push = pushed_ * pushed_ * (3.0f - 2.0f * pushed_);
  pose.at = Vector3Lerp(pose.at, pose.look, 0.3f * push);
  // Aside for the choices, which are on the right or on a tall screen below.
  const float aside = Smooth(along_ - 2.0f);
  const float tall = 2.0f * far * std::tan(pose.fovy * DEG2RAD / 2.0f);
  const Vector3 shift =
      aspect > 1.0f ? Vector3Scale(across, 0.12f * tall * aspect * aside)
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
  spots_.glow = glow_ + 0.25f * flare_ + 0.05f * std::sin(clock_ * 7.3f);
  for (const LoginView::World& world : view.worlds) {
    const auto gate = gates_.find(world.name);
    if (gate == gates_.end()) {
      spots_.worlds.emplace_back();
      continue;
    }
    spots_.worlds.push_back(spot(
        {gate->second.at.x, kArchSteps, gate->second.at.z},
        arch_.top() - kArchSteps + arch_.thick + 0.5f, arch_.half + arch_.thick,
        near(LoginView::Place::kGates) *
            Smooth((gate->second.risen - 0.6f) / 0.35f)));
  }
  for (const Figure& figure : view.characters) {
    const auto there = standing_.find(figure.id);
    if (there == standing_.end()) {
      spots_.characters.emplace_back();
      continue;
    }
    const float tall = there->second.figure.riding
                           ? 2.9f
                           : std::lerp(1.95f, 1.2f, there->second.seated);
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
  rlEnd();
}

void LoginScene::DrawPlume() const {
  // The crater is over the picture by the campfire.
  if (along_ > 1.6f && along_ < 2.3f) {
    return;
  }
  // In meters, of the card, whose foot is inside the crater.
  constexpr float kHalf = 150.0f;
  constexpr float kTall = 96.0f;
  const Vector3 foot{volcano_.x, 0.70f * volcano_.height, volcano_.z};
  const float strength = std::min(eruption_.strength() + 0.2f * stirred_, 1.0f);
  Vector3 flash{0.0f, 0.0f, 0.0f};
  if (!eruption_.bolts().empty()) {
    const Vector3 at = eruption_.bolts().back().middle;
    flash = {(at.x - foot.x) / kHalf, (at.y - foot.y) / kTall,
             (0.35f + 0.65f * jolts_) * eruption_.flash()};
  }
  Set(plume_shader_, "strength", &strength, SHADER_UNIFORM_FLOAT);
  Set(plume_shader_, "flash", &flash, SHADER_UNIFORM_VEC3);
  BeginShaderMode(plume_shader_);
  rlBegin(RL_TRIANGLES);
  const auto corner = [&](float u, float v) {
    Corner({foot.x + u * kHalf, foot.y + v * kTall, foot.z}, u, v);
  };
  corner(-1.0f, 0.0f);
  corner(1.0f, 0.0f);
  corner(1.0f, 1.0f);
  corner(-1.0f, 0.0f);
  corner(1.0f, 1.0f);
  corner(-1.0f, 1.0f);
  rlEnd();
  EndShaderMode();
}

void LoginScene::DrawGates() const {
  static const std::vector<Vector2> kRim = ArchRim(arch_, 12);
  const float middle_y = kArchSteps + 0.52f * (arch_.top() - kArchSteps);
  Set(gate_shader_, "eye", &camera_.position, SHADER_UNIFORM_VEC3);
  for (const auto& [name, gate] : gates_) {
    if (gate.lit <= 0.01f || gate.risen <= 0.01f || along_ > 1.9f) {
      continue;
    }
    const float down = kGateSunk * (1.0f - gate.risen);
    const Vector3 middle{gate.at.x, middle_y - down, gate.at.z};
    const float yaw = YawOf(gate.at);
    const auto at = [&](Vector2 rim) {
      return Vector3{gate.at.x + rim.x * std::cos(yaw), rim.y - down,
                     gate.at.z - rim.x * std::sin(yaw)};
    };
    const Vista& vista = *gate.vista;
    const float shine = 0.42f + 0.36f * gate.lit;
    const Vector4 light = ColorNormalize(ColorLerp(vista.light, WHITE, 0.45f));
    Set(gate_shader_, "shine", &shine, SHADER_UNIFORM_FLOAT);
    Set(gate_shader_, "middle", &middle, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "yaw", &yaw, SHADER_UNIFORM_FLOAT);
    Set(gate_shader_, "light", &light, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "open", &gate.open, SHADER_UNIFORM_FLOAT);
    Set(gate_shader_, "ring", &gate.ring, SHADER_UNIFORM_FLOAT);
    Set(gate_shader_, "low", &vista.low, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "high", &vista.high, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "sunAt", &vista.sun, SHADER_UNIFORM_VEC4);
    Set(gate_shader_, "sunColor", &vista.sun_color, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "far", &vista.far, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "near", &vista.near, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "ground", &vista.ground, SHADER_UNIFORM_VEC3);
    Set(gate_shader_, "ridges", &vista.ridges, SHADER_UNIFORM_VEC4);
    Set(gate_shader_, "air", &vista.air, SHADER_UNIFORM_VEC4);
    Set(gate_shader_, "flakes", &vista.flakes, SHADER_UNIFORM_VEC4);
    BeginShaderMode(gate_shader_);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(vista.light.r, vista.light.g, vista.light.b, 255);
    for (std::size_t k = 0; k < kRim.size(); ++k) {
      // The step closes it at the bottom.
      Corner(middle, 1.0f, 0.0f);
      Corner(at(kRim[k]), 0.0f, 0.0f);
      Corner(at(kRim[(k + 1) % kRim.size()]), 0.0f, 0.0f);
    }
    rlEnd();
    EndShaderMode();
  }
}

void LoginScene::DrawRunes() const {
  static const std::vector<ArchRune> kRunes = ArchRunes(arch_);
  constexpr float kHalf = 0.27f;
  if (along_ > 1.9f) {
    return;
  }
  Use(shader_, kRune, 1.9f);
  rlBegin(RL_TRIANGLES);
  for (const auto& [name, gate] : gates_) {
    if (gate.lit <= 0.05f) {
      continue;
    }
    const float down = kGateSunk * (1.0f - gate.risen);
    const float yaw = YawOf(gate.at);
    const Vector3 right{std::cos(yaw), 0.0f, -std::sin(yaw)};
    const Vector3 ahead{std::sin(yaw), 0.0f, std::cos(yaw)};
    const float reached = gate.woken * (kArchRuneSteps + 1.0f);
    const auto seed = static_cast<int>(10.0f * std::abs(gate.vista->low.x) +
                                       static_cast<float>(name.size()));
    int number = seed;
    for (const ArchRune& rune : kRunes) {
      ++number;
      const float since = reached - static_cast<float>(rune.step);
      const float lit = Smooth(1.4f * since);
      // Brightest as it lights.
      const float burst = lit * std::exp(-1.1f * std::max(since - 0.4f, 0.0f));
      const float pulse =
          1.0f + 0.10f * std::sin(clock_ * 1.6f - 0.7f * rune.step);
      const Vector3 at = Vector3Add({gate.at.x, rune.at.y - down, gate.at.z},
                                    Vector3Add(Vector3Scale(right, rune.at.x),
                                               Vector3Scale(ahead, rune.at.z)));
      const float c = std::cos(rune.lean);
      const float s = std::sin(rune.lean);
      const float half = kHalf * (1.0f + 0.25f * burst);
      Card(at,
           Vector3Scale(Vector3Add(Vector3Scale(right, c), {0.0f, -s, 0.0f}),
                        half),
           Vector3Scale(Vector3Add(Vector3Scale(right, s), {0.0f, c, 0.0f}),
                        half),
           WithAlpha(gate.vista->light,
                     gate.risen * (0.10f + 0.62f * lit * pulse + 0.4f * burst)),
           number);
    }
  }
  rlEnd();
}

void LoginScene::DrawEruption() const {
  const Sides sides = SidesOf(camera_);
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
  // Along the way it goes, as far as that shows.
  const auto streak = [&](Vector3 at, Vector3 way, float half, float wide,
                          Color color) {
    const Vector3 flat = Vector3Subtract(
        way, Vector3Scale(ahead, Vector3DotProduct(way, ahead)));
    const float length = Vector3Length(flat);
    const Vector3 up =
        length > 0.001f ? Vector3Scale(flat, 1.0f / length) : sides.up;
    Card(at, Vector3Scale(Vector3CrossProduct(up, ahead), wide),
         Vector3Scale(up, half), color, 1);
  };
  const float strength = eruption_.strength();
  Use(shader_, kGlow, 5.0f);
  rlBegin(RL_TRIANGLES);
  for (const Eruption::Thrown& spark : eruption_.sparks()) {
    const float age = spark.since / spark.flight;
    const Vector3 at = spark.At(spark.since);
    const Vector3 way{spark.speed.x,
                      spark.speed.y - Eruption::kGravity * spark.since,
                      spark.speed.z};
    const Color color =
        age < 0.45f ? ColorLerp(Color{255, 226, 150, 255},
                                Color{255, 138, 44, 255}, age / 0.45f)
                    : ColorLerp(Color{255, 138, 44, 255},
                                Color{170, 34, 14, 255}, (age - 0.45f) / 0.55f);
    streak(at, way, 1.6f * spark.size + 0.075f * Vector3Length(way),
           1.15f * spark.size, WithAlpha(color, 1.0f - 0.55f * age));
  }
  // A bomb with its trail, which cools behind it.
  std::vector<Bead> beads;
  for (const Eruption::Thrown& bomb : eruption_.bombs()) {
    constexpr int kTrail = 26;
    beads.clear();
    for (int k = kTrail; k >= 0; --k) {
      const float then = bomb.since - 0.045f * static_cast<float>(k);
      if (then < 0.0f) {
        continue;
      }
      const float cool = static_cast<float>(k) / kTrail;
      const float warm = 1.0f - cool;
      const float ragged =
          1.0f + 0.35f * std::sin(23.0f * then) * std::sin(37.0f * then);
      beads.push_back(
          {.at = bomb.At(then),
           .half = bomb.size * (0.10f + 0.75f * warm * warm) * ragged,
           .color = WithAlpha(
               ColorLerp(Color{255, 176, 84, 255}, Color{196, 34, 10, 255},
                         std::min(1.0f, 1.7f * cool)),
               0.8f * warm * warm)});
    }
    Strand(beads, camera_.position);
    const Vector3 at = bomb.At(bomb.since);
    const Vector3 way{bomb.speed.x,
                      bomb.speed.y - Eruption::kGravity * bomb.since,
                      bomb.speed.z};
    streak(at, way, 1.5f * bomb.size, 1.15f * bomb.size, {255, 206, 118, 255});
  }
  for (const Eruption::Splash& splash : eruption_.splashes()) {
    constexpr int kDrops = kFewer ? 18 : 40;
    const float t = splash.since;
    const float left = 1.0f - t / Eruption::kSplash;
    const float wide = splash.size * (2.5f + 7.5f * std::sqrt(1.0f - left));
    const Color hot{255, 150, 56, 255};
    Card({splash.at.x, 0.55f, splash.at.z}, {wide, 0.0f, 0.0f},
         {0.0f, 0.0f, -wide}, WithAlpha(hot, 0.6f * left * left), 1);
    const float puff = splash.size * (2.4f + 2.0f * (1.0f - left));
    Card({splash.at.x, 1.4f, splash.at.z}, Vector3Scale(sides.right, puff),
         Vector3Scale(sides.up, puff),
         WithAlpha(hot, 0.5f * left * left * left), 1);
    for (int k = 0; k < kDrops; ++k) {
      const auto roll = [&](int die) { return Unit(splash.seed, k, die); };
      const float up = (5.0f + 9.0f * roll(0)) * std::sqrt(splash.size);
      const float out = (0.8f + 3.4f * roll(1)) * splash.size;
      const float way = kTurn * roll(2);
      const Eruption::Thrown drop{
          .from = splash.at,
          .speed = {out * std::cos(way), up, out * std::sin(way)}};
      const Vector3 at = drop.At(t);
      if (at.y < 0.1f) {
        continue;
      }
      // Those by the camera would be as large as the runes.
      const float near =
          std::clamp(Vector3Distance(at, camera_.position) / 14.0f, 0.3f, 1.0f);
      const float small = near * (0.35f + 0.65f * roll(3) * roll(3));
      const Vector3 going{drop.speed.x, up - Eruption::kGravity * t,
                          drop.speed.z};
      streak(at, going, small * (0.10f + 0.035f * Vector3Length(going)),
             0.085f * small,
             WithAlpha(
                 ColorLerp(Color{255, 206, 118, 255}, Color{226, 60, 20, 255},
                           std::min(1.0f, t * (0.7f + roll(4)))),
                 left));
    }
  }
  const float bright = (0.35f + 0.65f * jolts_) * eruption_.flash();
  if (bright > 0.01f) {
    const auto strike = [&](const std::vector<Vector3>& path, float half,
                            Color color) {
      beads.clear();
      for (std::size_t k = 0; k < path.size(); ++k) {
        const float down =
            static_cast<float>(k) / static_cast<float>(path.size() - 1);
        beads.push_back({path[k], half * (1.0f - 0.7f * down), color});
      }
      Strand(beads, camera_.position);
    };
    const auto& paths = eruption_.bolts().back().paths;
    for (std::size_t i = 0; i < paths.size(); ++i) {
      const float share = i == 0 ? 1.0f : 0.5f;
      strike(paths[i], 0.75f * share, WithAlpha({226, 226, 255, 255}, bright));
      strike(paths[i], 5.0f * share,
             WithAlpha({120, 124, 255, 255}, 0.12f * bright * share));
    }
  }
  rlEnd();
  // On the lip of the crater and in the air over it.
  Use(shader_, kGlow, 1.0f + 0.8f * strength);
  rlBegin(RL_TRIANGLES);
  const float breath = 0.30f + 0.04f * std::sin(clock_ * 0.7f) +
                       0.12f * stirred_ + 0.22f * strength;
  const float grown = 1.0f + 0.5f * strength;
  Card({volcano_.x, 0.76f * volcano_.height, volcano_.z},
       Vector3Scale(sides.right, 36.0f * grown),
       Vector3Scale(sides.up, 26.0f * grown),
       WithAlpha({255, 128, 54, 255}, breath * std::min(glow_, 1.3f)), 1);
  rlEnd();
}

void LoginScene::DrawEmbers() const {
  constexpr Vector3 kBox{76.0f, 30.0f, 76.0f};
  const Sides sides = SidesOf(camera_);
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
  const auto wrap = [](float value, float size) {
    return value - size * std::floor(value / size);
  };
  const auto within = [&](Vector3 at, Vector3 middle, Vector3 box) {
    return Vector3{
        middle.x - box.x / 2.0f + wrap(at.x - middle.x + box.x / 2.0f, box.x),
        middle.y - box.y / 2.0f + wrap(at.y - middle.y + box.y / 2.0f, box.y),
        middle.z - box.z / 2.0f + wrap(at.z - middle.z + box.z / 2.0f, box.z)};
  };
  Use(shader_, kGlow, 2.4f);
  rlBegin(RL_TRIANGLES);
  Vector3 middle =
      Vector3Add(camera_.position, Vector3Scale(ahead, 0.45f * kBox.x));
  middle.y = kBox.y / 2.0f;
  for (int i = 0; i < kEmbers; ++i) {
    const auto roll = [i](int die) { return Unit(91, i, die); };
    const float phase = kTurn * roll(4);
    const Vector3 at =
        within({kBox.x * roll(0) + 0.35f * clock_ +
                    0.9f * std::sin(0.4f * clock_ + phase),
                kBox.y * roll(1) + (0.5f + 0.8f * roll(5)) * clock_,
                kBox.z * roll(2) + 0.7f * std::sin(0.33f * clock_ + phase)},
               middle, kBox);
    const float near = Vector3Distance(at, camera_.position);
    const float fade = Smooth((near - 3.0f) / 6.0f) * Smooth(at.y / 1.5f) *
                       Smooth((kBox.y - at.y) / 14.0f);
    const float twinkle =
        0.65f + 0.35f * std::sin(clock_ * (1.4f + 2.0f * roll(6)) + phase);
    // No smaller than a pixel or two, under which it would flicker.
    const float size =
        std::max(0.05f + 0.08f * roll(3) * roll(3), 0.0024f * near);
    const Color color =
        ColorLerp(Color{255, 96, 30, 255}, Color{255, 196, 110, 255}, roll(7));
    Card(at, Vector3Scale(sides.right, size),
         Vector3Scale(sides.up, 1.35f * size), WithAlpha(color, fade * twinkle),
         1);
  }
  rlEnd();
  // A few right by the camera, too near to be sharp.
  Use(shader_, kDisc, 1.0f);
  rlBegin(RL_TRIANGLES);
  constexpr Vector3 kNear{7.0f, 4.0f, 3.4f};
  const Vector3 close = Vector3Add(camera_.position, Vector3Scale(ahead, 3.0f));
  for (int i = 0; i < kNearEmbers; ++i) {
    const auto roll = [i](int die) { return Unit(57, i, die); };
    const float phase = kTurn * roll(4);
    const Vector3 at =
        within({kNear.x * roll(0) + 0.10f * clock_ +
                    0.2f * std::sin(0.5f * clock_ + phase),
                kNear.y * roll(1) + (0.16f + 0.2f * roll(5)) * clock_,
                kNear.z * roll(2)},
               close, kNear);
    const float in =
        Vector3DotProduct(Vector3Subtract(at, camera_.position), ahead);
    const float from_middle = std::abs(at.y - close.y) / (0.5f * kNear.y);
    const float fade = Smooth((in - 0.9f) / 0.8f) * Smooth((4.6f - in) / 1.0f) *
                       Smooth((1.0f - from_middle) / 0.2f);
    // Blurred the more, the nearer.
    const float size =
        (0.014f + 0.020f * roll(3)) * (0.6f + 4.2f / (in + 1.0f));
    Card(at, Vector3Scale(sides.right, size), Vector3Scale(sides.up, size),
         WithAlpha(ColorLerp(Color{255, 110, 40, 255},
                             Color{255, 186, 104, 255}, roll(7)),
                   fade * (0.10f + 0.14f * roll(6))),
         1);
  }
  rlEnd();
  // Light on the lava at each gate's feet.
  Use(shader_, kGlow, 1.0f);
  rlBegin(RL_TRIANGLES);
  for (const auto& [name, gate] : gates_) {
    const float strong = gate.lit * Smooth(2.0f * gate.risen - 1.0f) *
                         (1.0f + 0.9f * (1.0f - gate.ring) * gate.woken);
    const float breath = 1.0f + 0.06f * std::sin(clock_ * 0.9f + gate.at.x);
    Card({gate.at.x, 3.4f, gate.at.z + 2.0f}, Vector3Scale(sides.right, 6.5f),
         Vector3Scale(sides.up, 6.5f),
         WithAlpha(gate.vista->light, 0.12f * strong * breath), 1);
    Card({gate.at.x, 0.45f, gate.at.z + 3.6f}, {6.0f, 0.0f, 0.0f},
         {0.0f, 0.0f, -5.0f},
         WithAlpha(gate.vista->light, 0.3f * strong * breath), 1);
  }
  rlEnd();
}

void LoginScene::DrawFire() const {
  if (along_ < 1.2f) {
    return;
  }
  constexpr int kRising = kFewer ? 16 : 34;
  constexpr int kBurst = kFewer ? 24 : 60;
  const Sides sides = SidesOf(camera_);
  Use(shader_, kGlow, 3.0f);
  rlBegin(RL_TRIANGLES);
  for (const Vector3& foot : renderer_.campfires()) {
    for (int i = 0; i < kRising; ++i) {
      const auto roll = [i](int die) { return Unit(33, i, die); };
      const float lasts = 1.6f + 2.2f * roll(0);
      const float turns = clock_ / lasts + roll(1);
      const float age = turns - std::floor(turns);
      const float sway = 0.10f + 0.50f * age;
      const Vector3 at{
          foot.x + sway * std::sin(5.0f * age + kTurn * roll(2)) + 0.30f * age,
          foot.y + 0.3f + 3.4f * std::pow(age, 0.85f),
          foot.z + sway * std::cos(4.0f * age + kTurn * roll(3))};
      const float size = 0.013f + 0.012f * roll(4);
      Card(at, Vector3Scale(sides.right, size),
           Vector3Scale(sides.up, 1.8f * size),
           WithAlpha(ColorLerp(Color{255, 208, 124, 255},
                               Color{255, 84, 26, 255}, age),
                     Smooth((1.0f - age) / 0.5f)),
           1);
    }
  }
  const float since = clock_ - flared_at_;
  if (since < 2.6f) {
    const Vector3 foot = flares_;
    for (int i = 0; i < kBurst; ++i) {
      const auto roll = [i](int die) { return Unit(71, i, die); };
      const float lasts = 0.9f + 1.6f * roll(0);
      const float age = since / lasts;
      if (age >= 1.0f) {
        continue;
      }
      const float way = kTurn * roll(1);
      const float out =
          (0.25f + 1.1f * roll(2)) * (1.0f - std::exp(-2.5f * since));
      const Vector3 at{
          foot.x + out * std::cos(way) + 0.12f * std::sin(6.0f * since + way),
          foot.y + 0.35f +
              (1.4f + 3.0f * roll(3)) * (1.0f - std::exp(-1.5f * since)),
          foot.z + out * std::sin(way)};
      const float size = 0.016f + 0.014f * roll(4);
      Card(at, Vector3Scale(sides.right, size),
           Vector3Scale(sides.up, 1.6f * size),
           WithAlpha(ColorLerp(Color{255, 224, 150, 255},
                               Color{255, 92, 30, 255}, age),
                     Smooth((1.0f - age) / 0.4f)),
           1);
    }
    // The flames leap up, and settle.
    const float leap = flare_ * Smooth(since / 0.12f);
    Card({foot.x, foot.y + 0.55f + 0.35f * leap, foot.z},
         Vector3Scale(sides.right, 0.34f), {0.0f, 0.55f + 0.75f * leap, 0.0f},
         WithAlpha({255, 146, 48, 255}, 0.55f * leap), 1);
  }
  rlEnd();
  // What the fires light on the ground round them, and in the smoke.
  Use(shader_, kGlow, 1.0f);
  rlBegin(RL_TRIANGLES);
  for (const Vector3& foot : renderer_.campfires()) {
    const float flicker = 0.9f + 0.1f * std::sin(clock_ * 8.0f + foot.x);
    Card({foot.x, foot.y + 0.8f, foot.z}, Vector3Scale(sides.right, 1.9f),
         Vector3Scale(sides.up, 1.7f),
         WithAlpha({255, 122, 44, 255}, 0.20f * flicker * (1.0f + flare_)), 1);
  }
  rlEnd();
}

float LoginScene::RushAt(float z) const {
  // In meters to either side of the gate.
  constexpr float kFrom = 6.5f;
  if (along_ <= 1.02f || along_ >= 1.98f) {
    return 0.0f;
  }
  return Smooth(1.0f - std::abs(z - gate_z_) / kFrom);
}

void LoginScene::DrawRush() const {
  if (rush_ <= 0.0f) {
    return;
  }
  Color light = WHITE;
  float nearest = 1e9f;
  for (const auto& [name, gate] : gates_) {
    const float away = std::abs(gate.at.x - camera_.position.x);
    if (away < nearest) {
      nearest = away;
      light = gate.vista->light;
    }
  }
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera_.target, camera_.position));
  const Sides sides = SidesOf(camera_);
  // In meters, a card that covers the view, over everything.
  constexpr float kAway = 1.0f;
  const float tall = kAway * std::tan(camera_.fovy * DEG2RAD / 2.0f) * 1.1f;
  const float half = tall * std::max(aspect_, 1.0f);
  rlDrawRenderBatchActive();
  rlDisableDepthTest();
  Use(shader_, kRush, 1.5f);
  rlBegin(RL_TRIANGLES);
  Card(Vector3Add(camera_.position, Vector3Scale(ahead, kAway)),
       Vector3Scale(sides.right, half), Vector3Scale(sides.up, half),
       WithAlpha(light, rush_ * (0.35f + 0.65f * jolts_)), 1);
  rlEnd();
  rlDrawRenderBatchActive();
  rlEnableDepthTest();
}

std::vector<LoginScene::Thunder> LoginScene::TakeThunder() {
  std::vector<Thunder> heard;
  const Vector3 right = SidesOf(camera_).right;
  for (const Vector3& at : eruption_.TakeStruck()) {
    const Vector3 to = Vector3Subtract(at, camera_.position);
    const float away = Vector3Length(to);
    heard.push_back(
        {.away = away,
         .pan = Vector3DotProduct(to, right) / std::max(away, 1.0f)});
  }
  return heard;
}

float LoginScene::by_lava() const {
  return std::clamp((0.55f + 0.45f * Smooth(1.2f - along_)) * glow_, 0.0f,
                    1.0f);
}

float LoginScene::by_fire() const { return Smooth(along_ - 1.0f); }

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
  for (const Shader& shader : {shader_, gate_shader_, plume_shader_}) {
    Set(shader, "seconds", &clock_, SHADER_UNIFORM_FLOAT);
    Set(shader, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
    Set(shader, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
    Set(shader, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  }
  BeginMode3D(camera_);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  DrawPlume();
  Use(shader_, kLava, 3.0f * glow_);
  DrawModel(runs_, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  BeginShaderMode(shader_);
  DrawMist();
  EndShaderMode();
  // They hide what falls behind them.
  rlEnableDepthMask();
  DrawGates();
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ADDITIVE);
  BeginShaderMode(shader_);
  DrawRunes();
  DrawEruption();
  DrawEmbers();
  DrawFire();
  DrawRush();
  EndShaderMode();
  EndBlendMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
  EndMode3D();
}

}  // namespace nanommo
