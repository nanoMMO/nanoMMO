#include "tools/bench/client/frames.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iostream>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/camera.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "client/render/tally.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "tools/bench/client/frame.h"

namespace nanommo {

namespace {

constexpr float kStep = 1.0f / 60.0f;
constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
// In a land. The view turns once around at each.
constexpr int kPlaces = 8;
// Left out at each place, while caches fill.
constexpr int kSettles = 10;
// Of a day, in the morning.
constexpr float kDay = 0.4f;

struct Outfit {
  std::array<uint32_t, 5> wearing;
  uint32_t weapon = 0;
};

// Item ids. A 0 is nothing.
constexpr std::array<Outfit, 4> kOutfits = {{
    {.wearing = {8, 9, 10}, .weapon = 23},
    {.wearing = {45, 46, 47}, .weapon = 1},
    {.wearing = {4, 5, 7, 11}, .weapon = 6},
    {.wearing = {50, 51, 52, 53, 39}, .weapon = 28},
}};

class Frames {
 public:
  void Add(const FrameTime& time, double animating, Tally drawn) {
    whole_.push_back(animating + time.whole);
    main_thread_.push_back(animating + time.main_thread);
    animating_.push_back(animating);
    draws_ += drawn.draws;
    triangles_ += drawn.triangles;
  }

  double whole(double share) const { return Percentile(whole_, share); }
  double main_thread() const { return Percentile(main_thread_, 0.5); }
  double animating() const { return Percentile(animating_, 0.5); }
  int64_t draws() const { return draws_ / std::ssize(whole_); }
  int64_t triangles() const { return triangles_ / std::ssize(whole_); }

 private:
  static double Percentile(std::vector<double> values, double share) {
    const auto at =
        values.begin() + static_cast<std::ptrdiff_t>(
                             share * static_cast<double>(values.size() - 1));
    std::ranges::nth_element(values, at);
    return *at;
  }

  std::vector<double> whole_;
  std::vector<double> main_thread_;
  std::vector<double> animating_;
  int64_t draws_ = 0;
  int64_t triangles_ = 0;
};

// On a sunflower spiral over the land, where a player can stand.
std::vector<Vector3> PlacesIn(const Terrain& terrain) {
  constexpr int kTries = 400;
  constexpr float kGolden = 2.39996f;
  std::vector<Vector3> found;
  for (int k = 0; k < kTries; ++k) {
    const float share = (static_cast<float>(k) + 0.5f) / kTries;
    const float out = 0.9f * terrain.half_size() * std::sqrt(share);
    const float angle = kGolden * static_cast<float>(k);
    const float x = terrain.middle().x + out * std::sin(angle);
    const float z = terrain.middle().z + out * std::cos(angle);
    if (terrain.Walkable(x, z)) {
      found.push_back({x, terrain.Height(x, z), z});
    }
  }
  std::vector<Vector3> places;
  for (int k = 0; k < kPlaces && !found.empty(); ++k) {
    places.push_back(found[k * found.size() / kPlaces]);
  }
  return places;
}

Figure Someone(uint32_t number, Vector3 at, float yaw) {
  const Outfit& outfit = kOutfits[number % kOutfits.size()];
  Figure figure;
  figure.id = number + 1;
  figure.name = std::format("walker_{}", number);
  figure.you = number == 0;
  figure.level = 14;
  figure.health = figure.max_health = 100;
  figure.weapon = outfit.weapon;
  for (const uint32_t item : outfit.wearing) {
    if (item != 0) {
      figure.wearing.push_back(item);
    }
  }
  figure.position = at;
  figure.yaw = yaw;
  figure.from_time = figure.to_time = 1.0f;
  return figure;
}

// The player stands in the middle, and the others run in circles around it.
std::vector<Figure> CrowdAt(const Terrain& terrain, Vector3 middle, int others,
                            float seconds) {
  constexpr float kApart = 1.4f;
  constexpr float kRadius = 1.0f;
  constexpr float kPace = 4.0f;
  constexpr float kGolden = 2.39996f;
  std::vector<Figure> all = {Someone(0, middle, PI)};
  for (int i = 1; i <= others; ++i) {
    const auto number = static_cast<float>(i);
    const float out = 1.5f + kApart * std::sqrt(number);
    const float turned = number + seconds * kPace / kRadius;
    const float x = middle.x + out * std::sin(kGolden * number) +
                    kRadius * std::sin(turned);
    const float z = middle.z + out * std::cos(kGolden * number) +
                    kRadius * std::cos(turned);
    all.push_back(Someone(static_cast<uint32_t>(i),
                          {x, terrain.Height(x, z), z}, turned + PI / 2.0f));
  }
  return all;
}

class Bench {
 public:
  Bench(const Content& content, uint32_t seed)
      : content_(content),
        seed_(seed),
        renderer_(content),
        picture_(LoadRenderTexture(kBenchWidth, kBenchHeight)) {}
  ~Bench() { UnloadRenderTexture(picture_); }

  Bench(const Bench&) = delete;
  Bench& operator=(const Bench&) = delete;

  Terrain Enter(int land) {
    Terrain terrain(seed_ + Lands()[land].seed, ShapeOf(content_.world, land));
    renderer_.set_terrain(terrain, land);
    protocol::Sky sky;
    sky.set_day(kDay);
    renderer_.set_sky(sky, {});
    return terrain;
  }

  // Turns once around at each place.
  Frames Run(const Terrain& terrain, std::span<const Vector3> places,
             int others, const Drawing& drawing, int frames) {
    Frames taken;
    const int each = std::max(1, frames / static_cast<int>(places.size()));
    for (const Vector3 place : places) {
      FollowCamera camera;
      for (int frame = -kSettles; frame < each; ++frame) {
        seconds_ += kStep;
        const float turn = frame > 0 ? kTurn / static_cast<float>(each) : 0.0f;
        camera.Update(place, turn, 0.0f, 0.0f, terrain, renderer_.bulks(),
                      kStep);
        renderer_.set_camera(camera.camera(), true);
        const auto start = std::chrono::steady_clock::now();
        renderer_.set_figures(CrowdAt(terrain, place, others, seconds_));
        renderer_.Animate(kStep);
        const double animating =
            Milliseconds(std::chrono::steady_clock::now() - start);
        ResetTally();
        const FrameTime time = DrawFrame(renderer_, post_, drawing, picture_);
        if (frame >= 0) {
          taken.Add(time, animating, DrawnSoFar());
        }
      }
    }
    return taken;
  }

 private:
  const Content& content_;
  uint32_t seed_;
  Renderer renderer_;
  PostProcess post_;
  RenderTexture2D picture_;
  float seconds_ = 0.0f;
};

}  // namespace

void MeasureFrames(const Content& content, uint32_t seed, int frames) {
  Bench bench(content, seed);
  std::cout << std::format(
      "A frame at {} x {}, in milliseconds, with the draw calls and the "
      "triangles of High.\n\n"
      "| Land | Low | Medium | High | High, p99 | High, main thread "
      "| Draw calls | Triangles |\n|---|---|---|---|---|---|---|---|\n",
      kBenchWidth, kBenchHeight);
  for (int land = 0; land < std::ssize(Lands()); ++land) {
    const Terrain terrain = bench.Enter(land);
    const std::vector<Vector3> places = PlacesIn(terrain);
    if (places.empty()) {
      continue;
    }
    std::cout << "| " << Lands()[land].name;
    for (const Quality quality : {Quality::kLow, Quality::kMedium}) {
      const Frames taken = bench.Run(terrain, places, 0,
                                     DrawingOf({.quality = quality}), frames);
      std::cout << std::format(" | {:.1f}", taken.whole(0.5));
    }
    const Frames high = bench.Run(terrain, places, 0, Drawing{}, frames);
    std::cout << std::format(" | {:.1f} | {:.1f} | {:.1f} | {} | {} |\n",
                             high.whole(0.5), high.whole(0.99),
                             high.main_thread(), high.draws(), high.triangles())
              << std::flush;
  }

  // The square of Kindlewick, which has the most to draw besides.
  const Terrain terrain = bench.Enter(0);
  const Vector3 square{0.0f, terrain.Height(0.0f, 14.0f), 14.0f};
  std::cout << "\n| Other players in the town, on High | Median | p99 "
               "| Main thread | of that, animating | Draw calls | Triangles "
               "|\n|---|---|---|---|---|---|---|\n";
  for (const int others : {0, 25, 50, 100, 200}) {
    const Frames taken =
        bench.Run(terrain, {&square, 1}, others, Drawing{}, frames);
    std::cout << std::format(
                     "| {} | {:.1f} | {:.1f} | {:.1f} | {:.1f} | {} | {} |\n",
                     others, taken.whole(0.5), taken.whole(0.99),
                     taken.main_thread(), taken.animating(), taken.draws(),
                     taken.triangles())
              << std::flush;
  }
}

}  // namespace nanommo
