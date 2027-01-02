#include "client/render/login_scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/figures/slings.h"
#include "client/render/steps.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Fraction of the day, shortly after sunset with the windows lit.
constexpr float kEvening = 0.752f;

// Meters from the center line of the town wall to the character in front.
constexpr float kOutside = 24.0f;
// Radians to the left of the gate that the camera looks.
constexpr float kPast = 0.21f;

constexpr uint32_t kDraft = 0xFFFFFFFFu;

// Meters from the character in front, to the right and toward the town.
constexpr std::array<Vector2, 5> kPlaces = {
    {{0.0f, 0.0f}, {-1.9f, 2.0f}, {2.8f, 2.2f}, {4.2f, 3.6f}, {-3.5f, 3.4f}}};

// m/s, slower than in the game.
constexpr float kStroll = 1.3f;
// Seconds for a character to appear.
constexpr float kForming = 0.8f;

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

// Two-stage exponential smoothing in fixed steps of 240 Hz, which makes it
// independent of the frame rate.
void Follow(float& value, float& leading, float to, float rate, float seconds) {
  constexpr float kStep = 1.0f / 240.0f;
  for (const float gone : Steps(0.0f, seconds, kStep)) {
    const float share =
        1.0f - std::exp(-rate * std::min(seconds - gone, kStep));
    leading += (to - leading) * share;
    value += (leading - value) * share;
  }
}

// Radians that a mount is turned by, whose neck would hide the rider.
constexpr float kAside = -0.7f;

float TurnToward(float from, float to, float step) {
  return from + std::clamp(std::remainder(to - from, kTurn), -step, step);
}

}  // namespace

LoginStage LoginStageOf(const Terrain& terrain) {
  // The clock tower is over the lane from this gate.
  constexpr int kNorth = 0;
  const Place way_in = terrain.WayIn(kNorth);
  const LocalPlace gate = terrain.Local(way_in.x, way_in.z);
  const float out = std::max(std::hypot(gate.x, gate.z), 1.0f);
  const auto [x, z] = terrain.InWorld({.x = gate.x * (1.0f + kOutside / out),
                                       .z = gate.z * (1.0f + kOutside / out)});
  LoginStage stage;
  stage.at = {x, terrain.Height(x, z), z};
  stage.ahead = Vector3RotateByAxisAngle({-gate.x / out, 0.0f, -gate.z / out},
                                         {0.0f, 1.0f, 0.0f}, kPast);
  stage.right = {-stage.ahead.z, 0.0f, stage.ahead.x};
  return stage;
}

Vector3 LoginStage::Spot(const Terrain& terrain, float across,
                         float behind) const {
  const float x = at.x + across * right.x + behind * ahead.x;
  const float z = at.z + across * right.z + behind * ahead.z;
  return {x, terrain.Height(x, z), z};
}

Camera3D LoginStage::CameraAt(float close, float aspect) const {
  struct Shot {
    // Meters from the character in front.
    float back;
    float over;
    // Meters over the ground there that the middle of the view is at.
    float target;
    // Degrees.
    float fovy;
    // Position of the character across the window, in [-1, 1] from the middle.
    float across;
    // Radians to the right that the camera is turned.
    float turn;
  };
  // The logo is over the town. The column takes the left of a wide window and
  // the lower half of a tall one.
  constexpr std::array<Shot, 2> kWide = {
      {{20.0f, 4.0f, 7.9f, 40.0f, 0.26f, 0.0f},
       {7.4f, 1.35f, 2.0f, 36.0f, 0.12f, -0.08f}}};
  constexpr std::array<Shot, 2> kTall = {
      {{20.0f, 4.0f, 1.0f, 60.0f, 0.0f, 0.17f},
       {7.2f, 1.5f, -0.2f, 46.0f, 0.0f, 0.0f}}};
  const auto& [town, near] = aspect > 1.0f ? kWide : kTall;
  const auto between = [&](float Shot::*part) {
    return std::lerp(town.*part, near.*part, close);
  };
  const Shot shot{between(&Shot::back),   between(&Shot::over),
                  between(&Shot::target), between(&Shot::fovy),
                  between(&Shot::across), between(&Shot::turn)};
  const float half = std::tan(0.5f * shot.fovy * DEG2RAD);
  const float left = shot.across * half * aspect * shot.back;
  Camera3D camera{};
  camera.position =
      Vector3Add(Vector3Subtract(at, Vector3Scale(ahead, shot.back)),
                 {0.0f, shot.over, 0.0f});
  camera.target =
      Vector3Add(Vector3Add(at, {0.0f, shot.target, 0.0f}),
                 Vector3Scale(right, shot.back * std::tan(shot.turn)));
  camera.position = Vector3Subtract(camera.position, Vector3Scale(right, left));
  camera.target = Vector3Subtract(camera.target, Vector3Scale(right, left));
  camera.up = {0.0f, 1.0f, 0.0f};
  camera.fovy = shot.fovy;
  camera.projection = CAMERA_PERSPECTIVE;
  return camera;
}

LoginScene::LoginScene(Renderer& renderer, const Content& content,
                       const Terrain& terrain)
    : renderer_(renderer),
      terrain_(terrain),
      items_(content.items),
      stage_(LoginStageOf(terrain)) {
  protocol::Sky sky;
  sky.set_day(kEvening);
  sky.set_wind_x(0.9f);
  sky.set_wind_z(0.3f);
  renderer_.set_sky(sky, {.day_night = true, .weather = false});
  renderer_.set_gates();
  // What a world left behind.
  renderer_.set_drops({});
  renderer_.set_telegraphs({});
  renderer_.set_target(0);
  renderer_.set_destination(std::nullopt);
  renderer_.set_flag(std::nullopt);
}

LoginScene::~LoginScene() {
  renderer_.set_lamps({});
  renderer_.set_figures({});
}

void LoginScene::Update(const LoginView& view, float seconds, float width,
                        float height) {
  clock_ += seconds;
  MoveCharacters(view, seconds);
  MoveCamera(view, seconds, width / std::max(height, 1.0f));
  renderer_.Animate(seconds);
  Locate(view, width, height);
}

bool LoginScene::Rides(const Figure& figure) const {
  return std::ranges::any_of(figure.wearing, [this](uint32_t item) {
    const auto found = items_.by_id.find(item);
    return found != items_.by_id.end() && found->second.has_mount();
  });
}

void LoginScene::Stand(Figure figure, int place, float turn, float seconds) {
  const auto [entry, added] = standing_.try_emplace(figure.id);
  Standing& there = entry->second;
  there.place = place;
  const Vector2 spot = kPlaces[static_cast<std::size_t>(place)];
  const Vector3 to = stage_.Spot(terrain_, spot.x, spot.y);
  // Yaw 0 looks along +z.
  const float out = std::atan2(-stage_.ahead.x, -stage_.ahead.z);
  figure.riding = Rides(figure);
  const float yaw = out + (place == 0 ? turn : -0.09f * spot.x) +
                    (figure.riding ? kAside : 0.0f);
  figure.pose = kAtRest;
  figure.stows.fill(kKept);
  if (added) {
    there.at = to;
    there.yaw = yaw;
    there.figure.to_time = 1.7f * static_cast<float>(standing_.size());
  }
  there.formed = std::min(there.formed + seconds / kForming, 1.0f);
  const float gap = std::hypot(to.x - there.at.x, to.z - there.at.z);
  const bool walking = gap > 0.03f;
  if (walking) {
    const float pace = kStroll * std::min(1.0f, 0.25f + gap / 0.35f);
    const float step = std::min(pace * seconds / gap, 1.0f);
    there.at.x += (to.x - there.at.x) * step;
    there.at.z += (to.z - there.at.z) * step;
  }
  there.yaw = TurnToward(there.yaw, yaw, 5.0f * seconds);
  // Backward steps play the walk in reverse.
  const bool backward = place != 0;
  const Figure& was = there.figure;
  figure.from = was.from;
  figure.to = was.to;
  figure.from_time = was.from_time + seconds;
  figure.to_time = was.to_time + (walking && backward ? -seconds : seconds);
  figure.blend = std::min(was.blend + seconds / Animator::kBlendTime, 1.0f);
  const protocol::Motion motion =
      walking ? protocol::MOTION_WALK : protocol::MOTION_IDLE;
  if (motion != figure.to) {
    figure.from = figure.to;
    figure.from_time = figure.to_time;
    figure.to = motion;
    // Late in the clip, since reverse playback subtracts time.
    figure.to_time = walking ? 60.0f : 0.0f;
    figure.blend = 0.0f;
  }
  figure.position = {there.at.x, terrain_.Height(there.at.x, there.at.z),
                     there.at.z};
  figure.yaw = there.yaw;
  figure.dissolve = 1.0f - Smooth(there.formed);
  there.figure = std::move(figure);
}

void LoginScene::MoveCharacters(const LoginView& view, float seconds) {
  std::vector<uint32_t> here;
  if (view.close) {
    const bool drafting = view.draft.has_value();
    // Characters keep their places, and the picked one trades with whoever is
    // in front.
    std::array<uint32_t, kPlaces.size()> taken{};
    std::vector<const Figure*> unplaced;
    const auto front = [&](const Figure& each) {
      return !drafting && each.id == view.picked;
    };
    std::optional<int> freed;
    for (const Figure& each : view.characters) {
      const auto there = standing_.find(each.id);
      if (front(each)) {
        taken[0] = each.id;
        if (there != standing_.end() && there->second.place != 0) {
          freed = there->second.place;
        }
      } else if (there != standing_.end() && there->second.place != 0) {
        taken[static_cast<std::size_t>(there->second.place)] = each.id;
      } else {
        unplaced.push_back(&each);
      }
    }
    for (const Figure* each : unplaced) {
      std::size_t place = freed ? static_cast<std::size_t>(*freed) : 1;
      freed.reset();
      while (place < taken.size() && taken[place] != 0) {
        ++place;
      }
      if (place < taken.size()) {
        taken[place] = each->id;
      }
    }
    for (const Figure& each : view.characters) {
      const auto place = std::ranges::find(taken, each.id);
      if (place != taken.end()) {
        Stand(each, static_cast<int>(place - taken.begin()), view.turn,
              seconds);
        here.push_back(each.id);
      }
    }
    if (drafting) {
      Figure draft = *view.draft;
      draft.id = kDraft;
      Stand(draft, 0, view.turn, seconds);
      here.push_back(kDraft);
    }
  }
  std::vector<Figure> figures;
  for (auto& [id, there] : standing_) {
    if (std::ranges::find(here, id) == here.end()) {
      there.formed -= seconds / kForming;
      there.figure.to_time += seconds;
      there.figure.dissolve = 1.0f - Smooth(there.formed);
    }
    if (there.formed > 0.0f) {
      figures.push_back(there.figure);
    }
  }
  std::erase_if(standing_,
                [](const auto& entry) { return entry.second.formed <= 0.0f; });
  renderer_.set_figures(std::move(figures));
}

void LoginScene::MoveCamera(const LoginView& view, float seconds,
                            float aspect) {
  const float to = view.close ? 1.0f : 0.0f;
  if (!placed_) {
    placed_ = true;
    close_ = leading_ = to;
  }
  constexpr float kRate = 2.6f;
  Follow(close_, leading_, to, kRate, seconds);
  camera_ = stage_.CameraAt(close_, aspect);
  // Meters and radians per second of the slow drift.
  constexpr float kDrift = 0.35f;
  constexpr float kPace = 0.09f;
  const float drift = kDrift * std::sin(kPace * clock_);
  camera_.position =
      Vector3Add(camera_.position, Vector3Scale(stage_.right, drift));
  camera_.position.y =
      std::max(camera_.position.y,
               terrain_.Height(camera_.position.x, camera_.position.z) + 0.8f);
  renderer_.set_camera(camera_);
  // On the character in front, from over the left shoulder of the camera. The
  // others are out of reach.
  constexpr float kKey = 2.0f;
  const float key = kKey * close_;
  const Vector3 lamp = Vector3Add(
      stage_.at, Vector3Add(Vector3Scale(stage_.right, -0.9f),
                            Vector3Add(Vector3Scale(stage_.ahead, -2.0f),
                                       {0.0f, 2.3f, 0.0f})));
  renderer_.set_lamps({{.at = lamp,
                        .color = {key, 0.72f * key, 0.42f * key},
                        .reach = 4.2f,
                        .figures_alone = true}});
}

void LoginScene::Locate(const LoginView& view, float width, float height) {
  const Matrix seen = MatrixMultiply(
      GetCameraMatrix(camera_),
      MatrixPerspective(camera_.fovy * DEG2RAD, width / std::max(height, 1.0f),
                        0.1, 1000.0));
  const auto place = [&](Vector3 p) {
    const Quaternion q = QuaternionTransform({p.x, p.y, p.z, 1.0f}, seen);
    const float w = std::max(q.w, 0.01f);
    return Vector2{(q.x / w + 1.0f) * 0.5f * width,
                   (1.0f - q.y / w) * 0.5f * height};
  };
  spots_.clear();
  for (const Figure& figure : view.characters) {
    LoginSpot& spot = spots_.emplace_back();
    const auto there = standing_.find(figure.id);
    if (there == standing_.end()) {
      continue;
    }
    // Meters.
    constexpr float kHalf = 0.55f;
    const float tall = there->second.figure.riding ? 2.9f : 1.95f;
    const Vector3 foot = there->second.figure.position;
    spot.top = place({foot.x, foot.y + tall, foot.z});
    spot.foot = place(foot);
    spot.half =
        std::abs(place(Vector3Add(foot, Vector3Scale(stage_.right, kHalf))).x -
                 spot.foot.x);
    spot.shown = there->second.formed;
  }
}

}  // namespace nanommo
