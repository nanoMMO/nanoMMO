// The checkpoints of a training run side by side, above the curves. Reads the
// folder again each second, which shows a run while it trains.
//   nanommo_rl_wall <folder> [checkpoints]
//   nanommo_rl_wall <folder> [checkpoints] --picture <file.png> [seconds]

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <filesystem>  // NOLINT(build/c++17)
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include "machine-learning/body.h"
#include "machine-learning/drawing.h"
#include "machine-learning/run_folder.h"
#include "machine-learning/walker.h"

namespace nanommo {
namespace {

constexpr Color kBackground = {11, 5, 7, 255};
constexpr Color kCard = {30, 14, 17, 255};
constexpr Color kFloor = {126, 108, 92, 255};
constexpr Color kFloorLine = {104, 87, 74, 255};
constexpr Color kGrid = {84, 58, 56, 255};
constexpr Color kFloorText = {255, 248, 238, 255};
constexpr Color kNewest = {201, 138, 18, 255};
constexpr Color kText = {243, 233, 220, 255};
constexpr Color kMuted = {181, 162, 151, 255};
constexpr Color kCurve = {210, 142, 5, 255};
constexpr Color kTrail = {255, 211, 77, 255};
constexpr Color kShadow = {40, 26, 22, 9};

constexpr float kGap = 12;
constexpr float kHeader = 64;
constexpr float kCurves = 260;
/// Meters between the lines on the floor, and from the creature to the edge,
/// at the view distance of the spider.
constexpr float kSquare = 0.25f;
constexpr float kFloorReach = 5;

struct Order {
  double seconds;
  WalkCommand command;
  std::string text;
};

/// The same for all checkpoints, over and over.
Order OrderAt(const Creature& creature, double seconds) {
  const auto ahead = [](double length, double speed) {
    return Order{length,
                 {.forward = speed},
                 std::format("walk ahead at {:.1f} m/s", speed)};
  };
  const WalkCommand& arc = creature.arc;
  const std::array<Order, 5> orders = {{
      ahead(8, creature.easy.forward),
      {5, arc, "turn left while walking"},
      ahead(8, creature.fastest.forward),
      {5,
       {.forward = arc.forward, .turn = -arc.turn},
       "turn right while walking"},
      {3, {}, "stand still"},
  }};
  double round = 0;
  for (const Order& o : orders) round += o.seconds;
  double left = std::fmod(seconds, round);
  for (const Order& o : orders) {
    if (left < o.seconds) return o;
    left -= o.seconds;
  }
  return orders.back();
}

class Letters {
 public:
  Letters() {
    const std::string folder =
        std::string(GetApplicationDirectory()) + "fonts/";
    regular_ = Load(folder + "Commissioner-Regular.ttf");
    bold_ = Load(folder + "Commissioner-SemiBold.ttf");
  }
  ~Letters() {
    UnloadFont(regular_);
    UnloadFont(bold_);
  }
  Letters(const Letters&) = delete;
  Letters& operator=(const Letters&) = delete;

  void Regular(const std::string& text, float x, float y, float size,
               Color color) const {
    DrawTextEx(regular_, text.c_str(), {x, y}, size, 0, color);
  }
  void Bold(const std::string& text, float x, float y, float size,
            Color color) const {
    DrawTextEx(bold_, text.c_str(), {x, y}, size, 0, color);
  }
  float Width(const std::string& text, float size) const {
    return MeasureTextEx(regular_, text.c_str(), size, 0).x;
  }

 private:
  static Font Load(const std::string& path) {
    Font font = LoadFontEx(path.c_str(), 64, nullptr, 0);
    GenTextureMipmaps(&font.texture);
    SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    return font;
  }

  Font regular_;
  Font bold_;
};

/// BeginMode3D in a part of the window. EndMode3D and EndPart end it.
void BeginPart(const Rectangle& part, const Camera3D& camera) {
  rlDrawRenderBatchActive();
  const float scale = static_cast<float>(GetRenderHeight()) / GetScreenHeight();
  const auto pixels = [scale](float v) { return static_cast<int>(v * scale); };
  const float under = GetScreenHeight() - part.y - part.height;
  rlViewport(pixels(part.x), pixels(under), pixels(part.width),
             pixels(part.height));
  BeginScissorMode(static_cast<int>(part.x), static_cast<int>(part.y),
                   static_cast<int>(part.width), static_cast<int>(part.height));
  rlMatrixMode(RL_PROJECTION);
  rlPushMatrix();
  rlLoadIdentity();
  const double top = 0.05 * std::tan(camera.fovy * 0.5 * DEG2RAD);
  const double right = top * part.width / part.height;
  rlFrustum(-right, right, -top, top, 0.05, 100);
  rlMatrixMode(RL_MODELVIEW);
  rlLoadIdentity();
  rlMultMatrixf(
      MatrixToFloat(MatrixLookAt(camera.position, camera.target, camera.up)));
  rlEnableDepthTest();
}

void EndPart() {
  EndScissorMode();
  rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
}

/// One creature on a checkpoint's policy.
class Walking {
 public:
  explicit Walking(const Policy& policy)
      : walker_(policy),
        scale_(static_cast<float>(policy.creature->view_distance)) {
    walker_.Reset(0, 0, 0);
  }

  void Step(const WalkCommand& command) {
    walker_.Step(command);
    const mjData& d = walker_.body().data();
    const BodySense sense = walker_.body().Sense();
    // Averages over about a second.
    speed_ += (std::hypot(sense.velocity[0], sense.velocity[1]) - speed_) / 50;
    if (++steps_ % 5 == 0) trail_.push_back(ToScreen(d.qpos));
    if (trail_.size() > 100) trail_.pop_front();
    lying_ = walker_.body().Fallen(d.qpos[2]) ? lying_ + 1 : 0;
    if (lying_ == 1) falls_++;
    if (lying_ > 75) {
      walker_.Reset(0, 0, 0);
      trail_.clear();
      lying_ = 0;
    }
    if (std::hypot(d.qpos[0], d.qpos[1]) > 6) Recentre();
  }

  void Draw(Painter& painter, const Rectangle& part) const {
    const Vector3 body = ToScreen(walker_.body().data().qpos);
    BeginPart(part, CameraAt(walker_.body()));
    const float side = 2 * kFloorReach * scale_;
    DrawPlane({body.x, -0.002f, body.z}, {side, side}, kFloor);
    DrawFloorLines(body);
    // Discs that add up to a soft shadow.
    const float step = 0.011f * scale_;
    for (int i = 1; i <= 25; i++) {
      DrawCylinder({body.x, 0.0001f * i, body.z}, step * i, step * i, 0, 32,
                   kShadow);
    }
    for (size_t i = 1; i < trail_.size(); i++) {
      const Color faded =
          Fade(kTrail, 0.8f * static_cast<float>(i) / trail_.size());
      const Vector3 a = {trail_[i - 1].x, 0.002f, trail_[i - 1].z};
      const Vector3 b = {trail_[i].x, 0.002f, trail_[i].z};
      DrawCylinderEx(a, b, 0.006f, 0.006f, 6, faded);
    }
    DrawCreature(painter, walker_.body());
    EndMode3D();
    EndPart();
  }

  double speed() const { return speed_; }
  int falls() const { return falls_; }

 private:
  /// MuJoCo's ground ends 8 m from the center.
  void Recentre() {
    const Vector3 was = ToScreen(walker_.body().data().qpos);
    walker_.Recentre();
    for (Vector3& p : trail_) p = {p.x - was.x, p.y, p.z - was.z};
    lines_.x = std::fmod(lines_.x - was.x, kSquare * scale_);
    lines_.y = std::fmod(lines_.y - was.z, kSquare * scale_);
  }

  void DrawFloorLines(const Vector3& body) const {
    const float square = kSquare * scale_;
    const float reach = 2 * kFloorReach * scale_;
    const auto first = [&](float center, float offset) {
      return std::floor((center - reach / 2) / square) * square + offset;
    };
    const float x0 = first(body.x, lines_.x);
    const float z0 = first(body.z, lines_.y);
    for (int i = 0; i <= static_cast<int>(reach / square); i++) {
      const float v = static_cast<float>(i) * square;
      DrawLine3D({x0 + v, 0, z0}, {x0 + v, 0, z0 + reach}, kFloorLine);
      DrawLine3D({x0, 0, z0 + v}, {x0 + reach, 0, z0 + v}, kFloorLine);
    }
  }

  CreatureWalker walker_;
  float scale_;
  std::deque<Vector3> trail_;
  Vector2 lines_ = {};
  double speed_ = 0;
  int steps_ = 0;
  int lying_ = 0;
  int falls_ = 0;
};

/// The largest of 1, 2 and 5 times a power of ten that splits `span` in at
/// least `parts`.
double Tick(double span, int parts) {
  const double most = span / parts;
  const double ten = std::pow(10, std::floor(std::log10(most)));
  for (double m : {5.0, 2.0}) {
    if (m * ten <= most) return m * ten;
  }
  return ten;
}

struct Curve {
  std::string title;
  std::vector<Vector2> points;
  /// Of the y axis.
  float bottom = 0;
  float top = 1;
  std::string format = "{:.0f}";
  std::string last_format = "{:.0f}";
  bool dots = false;
  bool whole = false;
  std::optional<float> asked;
};

void DrawCurve(const Letters& letters, const Curve& curve, float millions,
               const Rectangle& card) {
  DrawRectangleRounded(card, 0.04f, 8, kCard);
  letters.Bold(curve.title, card.x + 16, card.y + 12, 20, kText);
  const Rectangle plot = {card.x + 62, card.y + 50, card.width - 122,
                          card.height - 84};
  const auto at = [&](const Vector2& v) {
    const float up = (v.y - curve.bottom) / (curve.top - curve.bottom);
    return Vector2{plot.x + v.x / millions * plot.width,
                   plot.y + (1 - std::clamp(up, 0.0f, 1.0f)) * plot.height};
  };
  const auto label = [&](double v) {
    return std::vformat(curve.format, std::make_format_args(v));
  };
  double step_y = Tick(curve.top - curve.bottom, 3);
  if (curve.whole) step_y = std::max(step_y, 1.0);
  const int lowest = static_cast<int>(std::ceil(curve.bottom / step_y));
  for (int i = lowest; i * step_y <= curve.top * 1.001; i++) {
    const double v = i * step_y;
    const float y = at({0, static_cast<float>(v)}).y;
    DrawLineEx({plot.x, y}, {plot.x + plot.width, y}, 1, kGrid);
    const std::string text = label(v);
    letters.Regular(text, plot.x - 10 - letters.Width(text, 16), y - 8, 16,
                    kMuted);
  }
  const double step_x = Tick(millions, 4);
  for (int i = 0; i * step_x <= millions * 1.001; i++) {
    const double v = i * step_x;
    const std::string text = std::format("{:.0f}M", v);
    letters.Regular(
        text, at({static_cast<float>(v), 0}).x - letters.Width(text, 16) / 2,
        plot.y + plot.height + 8, 16, kMuted);
  }
  if (curve.asked) {
    const float y = at({0, *curve.asked}).y;
    for (int i = 0; i < static_cast<int>(plot.width / 10); i++) {
      const float x = static_cast<float>(i) * 10;
      DrawLineEx({plot.x + x, y}, {plot.x + std::min(x + 6, plot.width), y},
                 1.5f, kMuted);
    }
    letters.Regular("asked", plot.x + plot.width + 10, y - 8, 16, kMuted);
  }
  if (curve.points.empty()) return;
  for (size_t i = 1; i < curve.points.size(); i++) {
    DrawLineEx(at(curve.points[i - 1]), at(curve.points[i]), 2, kCurve);
  }
  if (curve.dots) {
    for (const Vector2& p : curve.points) DrawCircleV(at(p), 3, kCurve);
  }
  const Vector2 end = at(curve.points.back());
  DrawCircleV(end, 7, kCard);
  DrawCircleV(end, 5, kCurve);
  float y = end.y - 10;
  if (curve.asked) {
    const float asked = at({0, *curve.asked}).y;
    if (std::abs(asked - end.y) < 20) y = asked + (end.y > asked ? 8 : -28);
  }
  const double last = curve.points.back().y;
  letters.Bold(std::vformat(curve.last_format, std::make_format_args(last)),
               end.x + 12, y, 20, kText);
}

class Wall {
 public:
  Wall(std::filesystem::path folder, int count)
      : run_(std::move(folder)), count_(count) {}

  /// Returns whether it loaded a checkpoint.
  bool Read() {
    if (!run_.Read()) return false;
    std::map<int, std::unique_ptr<Walking>> chosen;
    for (const Checkpoint& c : run_.Chosen(count_)) {
      const auto found = walking_.find(c.millions);
      chosen[c.millions] =
          found != walking_.end()
              ? std::move(found->second)
              : std::make_unique<Walking>(run_.known().at(c.millions).policy);
    }
    walking_ = std::move(chosen);
    return true;
  }

  const Creature& creature() const { return run_.creature(); }

  void Step(const WalkCommand& command) {
    for (auto& [millions, walking] : walking_) walking->Step(command);
  }

  void Draw(Painter& painter, const Letters& letters,
            const std::string& order) const {
    const float width = GetScreenWidth();
    const float height = GetScreenHeight();
    ClearBackground(kBackground);
    std::string name = creature().name;
    std::ranges::replace(name, '-', ' ');
    const std::string title =
        std::format("Reinforcement learning, a {} learns to walk", name);
    letters.Bold(title, 2 * kGap, 18, 28, kText);
    const double millions =
        run_.progress().empty() ? 0 : run_.progress().back().millions;
    const double hours = millions * 1e6 * CreatureBody::kControlStep / 3600;
    letters.Regular(
        std::format("{:.1f} million steps, {:.0f} hours of practice", millions,
                    hours),
        5 * kGap + letters.Width(title, 28), 20, 24, kCurve);
    const std::string all = "All are told to " + order;
    letters.Regular(all, width - 2 * kGap - letters.Width(all, 24), 20, 24,
                    kText);
    const Rectangle place = {kGap, kHeader, width - 2 * kGap,
                             height - kHeader - kCurves - 2 * kGap};
    if (walking_.empty()) {
      const std::string text = "Waiting for the first checkpoint";
      letters.Regular(text, (width - letters.Width(text, 28)) / 2,
                      place.y + place.height / 2 - 14, 28, kMuted);
    }
    DrawWalking(painter, letters, place);
    DrawCurves(letters, {kGap, height - kCurves - kGap, place.width, kCurves});
  }

 private:
  void DrawWalking(Painter& painter, const Letters& letters,
                   const Rectangle& place) const {
    const int count = static_cast<int>(walking_.size());
    if (count == 0) return;
    const int rows = count > 3 ? 2 : 1;
    const int columns = (count + rows - 1) / rows;
    const float w = (place.width - kGap * (columns - 1)) / columns;
    const float h = (place.height - kGap * (rows - 1)) / rows;
    int i = 0;
    for (const auto& [millions, walking] : walking_) {
      const int column = i % columns;
      const int row = i / columns;
      const Rectangle part = {place.x + column * (w + kGap),
                              place.y + row * (h + kGap), w, h};
      i++;
      walking->Draw(painter, part);
      if (i == count) DrawRectangleLinesEx(part, 3, kNewest);
      const Walk& walk = run_.known().at(millions).walk;
      letters.Bold(millions == 0
                       ? std::string("Untrained")
                       : std::format("After {} million steps", millions),
                   part.x + 16, part.y + 12, 26, kFloorText);
      letters.Regular(
          std::format("{:.2f} m/s, {} of {} legs stepping", walking->speed(),
                      walk.legs, creature().legs.size()),
          part.x + 16, part.y + 42, 20, kFloorText);
      if (walking->falls() > 0) {
        letters.Regular(walking->falls() == 1
                            ? std::string("fell once")
                            : std::format("fell {} times", walking->falls()),
                        part.x + 16, part.y + 66, 20, kFloorText);
      }
      if (i == count) {
        letters.Bold("newest", part.x + part.width - 84, part.y + 14, 20,
                     kFloorText);
      }
    }
  }

  void DrawCurves(const Letters& letters, const Rectangle& place) const {
    Curve reward{.title = "Reward per episode", .top = 100};
    for (const Progress& p : Averaged(run_.progress(), 250)) {
      const auto y = static_cast<float>(p.reward);
      reward.points.push_back({static_cast<float>(p.millions), y});
      reward.bottom = std::min(reward.bottom, y * 1.1f);
      reward.top = std::max(reward.top, y * 1.1f);
    }
    const double asked = creature().easy.forward;
    Curve speed{.title = std::format("Speed when asked for {:.1f} m/s", asked),
                .top = static_cast<float>(1.5 * asked),
                .format = "{:.1f}",
                .last_format = "{:.2f}",
                .dots = true,
                .asked = static_cast<float>(asked)};
    Curve legs{.title = "Legs that step",
               .top = static_cast<float>(creature().legs.size()),
               .dots = true,
               .whole = true};
    for (const auto& [millions, known] : run_.known()) {
      const auto x = static_cast<float>(millions);
      speed.points.push_back({x, static_cast<float>(known.walk.speed)});
      legs.points.push_back({x, static_cast<float>(known.walk.legs)});
    }
    float millions = 5;
    if (!reward.points.empty()) {
      millions = std::max(millions, reward.points.back().x);
    }
    if (!speed.points.empty()) {
      millions = std::max(millions, speed.points.back().x);
    }
    const float w = (place.width - 2 * kGap) / 3;
    int i = 0;
    for (const Curve* curve : {&reward, &speed, &legs}) {
      DrawCurve(letters, *curve, millions,
                {place.x + i * (w + kGap), place.y, w, place.height});
      i++;
    }
  }

  RunFolder run_;
  int count_;
  std::map<int, std::unique_ptr<Walking>> walking_;
};

struct Picture {
  std::string path;
  double seconds = 6;
};

void Run(Wall& wall, const std::optional<Picture>& picture) {
  Painter painter;
  const Letters letters;
  const auto draw = [&](const std::string& order) {
    BeginDrawing();
    wall.Draw(painter, letters, order);
    EndDrawing();
  };
  if (picture) {
    while (wall.Read()) {
    }
    const int steps =
        static_cast<int>(picture->seconds / CreatureBody::kControlStep);
    for (int i = 0; i < steps; i++) {
      wall.Step(
          OrderAt(wall.creature(), i * CreatureBody::kControlStep).command);
    }
    const double t = steps * CreatureBody::kControlStep;
    draw(OrderAt(wall.creature(), t).text);
    draw(OrderAt(wall.creature(), t).text);
    Image image = LoadImageFromScreen();
    ExportImage(image, picture->path.c_str());
    UnloadImage(image);
    return;
  }
  double walked = 0;
  double ahead = 0;
  double read = -1;
  bool more = true;
  while (!WindowShouldClose()) {
    if (more || GetTime() - read >= 1) {
      more = wall.Read();
      read = GetTime();
    }
    const WalkCommand keys = FromKeys(wall.creature());
    const bool steered = keys.forward != 0 || keys.left != 0 || keys.turn != 0;
    ahead = std::min(ahead + GetFrameTime(), 5 * CreatureBody::kControlStep);
    while (ahead >= CreatureBody::kControlStep) {
      ahead -= CreatureBody::kControlStep;
      walked += CreatureBody::kControlStep;
      wall.Step(steered ? keys : OrderAt(wall.creature(), walked).command);
    }
    draw(steered ? "follow the keyboard"
                 : OrderAt(wall.creature(), walked).text);
  }
}

}  // namespace
}  // namespace nanommo

int main(int argc, char** argv) {
  std::vector<std::string> args(argv + 1, argv + argc);
  std::optional<nanommo::Picture> picture;
  if (const auto at = std::ranges::find(args, "--picture");
      args.end() - at >= 2) {
    picture = nanommo::Picture{.path = at[1]};
    if (args.end() - at >= 3) {
      picture->seconds = std::strtod(at[2].c_str(), nullptr);
    }
    args.erase(at, args.end());
  }
  const int count =
      args.size() > 1
          ? static_cast<int>(std::strtol(args[1].c_str(), nullptr, 10))
          : 8;
  if (args.empty() || args.size() > 2 || count < 1) {
    std::cerr << "usage: nanommo_rl_wall <folder> [checkpoints] "
                 "[--picture <file.png> [seconds]]\n";
    return 2;
  }
  SetTraceLogLevel(LOG_WARNING);
  unsigned int flags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI;
  flags |= picture ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE;
  SetConfigFlags(flags);
  InitWindow(1920, 1080, "nanoMMO training");
  SetTargetFPS(60);
  {
    nanommo::Wall wall(args[0], count);
    nanommo::Run(wall, picture);
  }
  CloseWindow();
}
