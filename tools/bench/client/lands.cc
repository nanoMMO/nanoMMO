#include "tools/bench/client/lands.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/camera.h"
#include "client/render/graphics.h"
#include "client/render/postprocess.h"
#include "client/render/renderer.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "tools/bench/client/memory.h"

namespace nanommo {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kWidth = 1920;
constexpr int kHeight = 1080;

double Milliseconds(Clock::duration took) {
  return std::chrono::duration<double, std::milli>(took).count();
}

// Over what was there before, which can be more.
double Megabytes(std::size_t bytes, std::size_t before) {
  return (static_cast<double>(bytes) - static_cast<double>(before)) / 1e6;
}

struct Part {
  std::string name;
  double milliseconds = 0.0;
  /// Up to the end of this part, over what there was before the land.
  double heap = 0.0;
  double gpu = 0.0;
};

struct Cost {
  std::string land;
  double terrain_ms = 0.0;
  double terrain_heap = 0.0;
  std::vector<Part> parts;
  double heap = 0.0;
  double heap_peak = 0.0;
  double buffers = 0.0;
  double textures = 0.0;
  double first_frame_ms = 0.0;
  double later_frame_ms = 0.0;

  double set_ms() const {
    double sum = 0.0;
    for (const Part& part : parts) {
      sum += part.milliseconds;
    }
    return sum;
  }
};

// Draws a frame as the game does, and waits for it.
double DrawFrame(Renderer& renderer, PostProcess& post, const Drawing& drawing,
                 const RenderTexture2D& picture) {
  const Clock::time_point start = Clock::now();
  renderer.set_shadows(drawing.shadows);
  renderer.set_soft_light(drawing.soft_light);
  renderer.set_reflections(drawing.reflections);
  renderer.set_grass(drawing.grass);
  post.Begin(drawing, kWidth, kHeight);
  post.set_sun(renderer.camera(), renderer.atmosphere());
  renderer.set_heat(post.heat());
  renderer.Draw();
  post.End();
  post.DrawOnto(picture);
  FinishGpu();
  return Milliseconds(Clock::now() - start);
}

void LookAcross(Renderer& renderer, const Terrain& terrain) {
  constexpr float kFrom = 40.0f;
  FollowCamera camera;
  camera.Update({0.0f, terrain.Height(0.0f, kFrom), kFrom}, 0.0f, 0.0f, 0.0f,
                terrain, renderer.bulks(), 0.0f);
  renderer.set_camera(camera.camera());
}

// The time of each part of the fastest of several runs.
std::vector<Part> TimeParts(Renderer& renderer, const Terrain& terrain,
                            int land, int runs) {
  std::vector<Part> fastest;
  double least = 0.0;
  for (int run = 0; run < runs; ++run) {
    std::vector<Part> parts;
    double sum = 0.0;
    Clock::time_point last = Clock::now();
    renderer.set_progress([&](std::string_view name) {
      const Clock::time_point now = Clock::now();
      parts.push_back({.name = std::string(name),
                       .milliseconds = Milliseconds(now - last)});
      sum += parts.back().milliseconds;
      last = Clock::now();
    });
    renderer.set_terrain(terrain, land);
    if (run == 0 || sum < least) {
      least = sum;
      fastest = std::move(parts);
    }
  }
  renderer.set_progress({});
  return fastest;
}

// Fills in the memory after each part, and the highest of the heap.
void WeighParts(Renderer& renderer, const Terrain& terrain, int land,
                Cost& cost) {
  std::size_t heap = 0;
  GpuBytes gpu;
  std::optional<HeapPeak> peak;
  std::size_t nth = 0;
  renderer.set_progress([&](std::string_view) {
    const GpuBytes now = GpuBytesInUse();
    if (nth == 0) {
      gpu = now;
      heap = HeapBytes();
      peak.emplace();
    }
    cost.parts[nth].heap = Megabytes(HeapBytes(), heap);
    cost.parts[nth].gpu = Megabytes(now.sum(), gpu.sum());
    cost.buffers = Megabytes(now.buffers, gpu.buffers);
    cost.textures = Megabytes(now.textures, gpu.textures);
    ++nth;
  });
  renderer.set_terrain(terrain, land);
  renderer.set_progress({});
  cost.heap = Megabytes(HeapBytes(), heap);
  cost.heap_peak = Megabytes(peak->bytes(), heap);
}

Cost Measure(Renderer& renderer, PostProcess& post,
             const RenderTexture2D& picture, const Content& content, int land,
             uint32_t seed, int runs) {
  Cost cost{.land = Lands()[land].name};
  const IslandShape shape = ShapeOf(content.world, land);
  const uint32_t own_seed = seed + Lands()[land].seed;
  for (int run = 0; run < runs; ++run) {
    const Clock::time_point start = Clock::now();
    const Terrain made(own_seed, shape);
    const double took = Milliseconds(Clock::now() - start);
    cost.terrain_ms = run == 0 ? took : std::min(cost.terrain_ms, took);
  }
  const std::size_t before = HeapBytes();
  const auto terrain = std::make_unique<Terrain>(own_seed, shape);
  cost.terrain_heap = Megabytes(HeapBytes(), before);

  cost.parts = TimeParts(renderer, *terrain, land, runs);
  WeighParts(renderer, *terrain, land, cost);

  LookAcross(renderer, *terrain);
  cost.first_frame_ms = DrawFrame(renderer, post, Drawing{}, picture);
  constexpr int kLater = 20;
  cost.later_frame_ms = cost.first_frame_ms;
  for (int frame = 0; frame < kLater; ++frame) {
    cost.later_frame_ms = std::min(
        cost.later_frame_ms, DrawFrame(renderer, post, Drawing{}, picture));
  }
  return cost;
}

void PrintRow(const std::string& name, const std::vector<Cost>& costs,
              const std::function<double(const Cost&)>& value) {
  std::cout << "| " << name << " |";
  for (const Cost& cost : costs) {
    std::cout << std::format(" {:.1f} |", value(cost));
  }
  std::cout << "\n";
}

void PrintHead(const std::string& title, const std::vector<Cost>& costs) {
  std::cout << "\n| " << title << " |";
  for (const Cost& cost : costs) {
    std::cout << " " << cost.land << " |";
  }
  std::cout << "\n|---|";
  for (std::size_t k = 0; k < costs.size(); ++k) {
    std::cout << "---|";
  }
  std::cout << "\n";
}

void PrintCosts(const std::vector<Cost>& costs) {
  PrintHead("Milliseconds", costs);
  PrintRow("`Terrain`", costs, &Cost::terrain_ms);
  PrintRow("`set_terrain`", costs, &Cost::set_ms);
  for (std::size_t k = 0; k < costs.front().parts.size(); ++k) {
    PrintRow("of that, " + costs.front().parts[k].name, costs,
             [k](const Cost& cost) { return cost.parts[k].milliseconds; });
  }
  PrintRow("the first frame", costs, &Cost::first_frame_ms);
  PrintRow("the fastest of 20 later ones", costs, &Cost::later_frame_ms);

  PrintHead("MB", costs);
  PrintRow("RAM, `Terrain`", costs, &Cost::terrain_heap);
  PrintRow("RAM, the scene", costs, &Cost::heap);
  PrintRow("RAM, the most while it's built", costs, &Cost::heap_peak);
  PrintRow("GPU, vertices", costs, &Cost::buffers);
  PrintRow("GPU, textures", costs, &Cost::textures);

  for (const auto& [title, value] :
       {std::pair{"RAM after each part, MB", &Part::heap},
        std::pair{"GPU after each part, MB", &Part::gpu}}) {
    PrintHead(title, costs);
    for (std::size_t k = 0; k < costs.front().parts.size(); ++k) {
      PrintRow(costs.front().parts[k].name, costs,
               [k, value](const Cost& cost) { return cost.parts[k].*value; });
    }
  }
}

}  // namespace

void MeasureLands(const Content& content, uint32_t seed, int runs) {
  const RenderTexture2D picture = LoadRenderTexture(kWidth, kHeight);
  const GpuBytes bare = GpuBytesInUse();
  const std::size_t bare_heap = HeapBytes();
  Renderer renderer(content);
  const GpuBytes ready = GpuBytesInUse();
  std::cout << std::format(
      "The renderer without a land has {:.1f} MB in RAM, and {:.1f} MB of "
      "vertices\nand {:.1f} MB of textures on the GPU.\n",
      Megabytes(HeapBytes(), bare_heap), Megabytes(ready.buffers, bare.buffers),
      Megabytes(ready.textures, bare.textures));
  std::vector<Cost> costs;
  {
    PostProcess post;
    for (int land = 0; land < static_cast<int>(Lands().size()); ++land) {
      costs.push_back(
          Measure(renderer, post, picture, content, land, seed, runs));
    }
  }
  PrintCosts(costs);

  // set_terrain() has no part that depends on the quality, which leaves the
  // targets that a frame is drawn to.
  std::cout << std::format(
      "\n| GPU at {} x {}, MB | The land | Its targets |\n"
      "|---|---|---|\n",
      kWidth, kHeight);
  for (const auto& [name, quality] :
       {std::pair{"Low", Quality::kLow}, std::pair{"Medium", Quality::kMedium},
        std::pair{"High", Quality::kHigh}}) {
    Renderer own(content);
    const Terrain terrain(seed, ShapeOf(content.world, 0));
    const GpuBytes empty = GpuBytesInUse();
    own.set_terrain(terrain, 0);
    const GpuBytes land = GpuBytesInUse();
    PostProcess post;
    LookAcross(own, terrain);
    DrawFrame(own, post, DrawingOf(quality), picture);
    const GpuBytes drawn = GpuBytesInUse();
    std::cout << std::format("| {} | {:.1f} | {:.1f} |\n", name,
                             Megabytes(land.sum(), empty.sum()),
                             Megabytes(drawn.sum(), land.sum()));
  }
  UnloadRenderTexture(picture);
}

}  // namespace nanommo
