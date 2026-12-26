#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "absl/strings/numbers.h"

#include "client/figures/characters.h"
#include "client/platform/window.h"
#include "client/render/camera.h"
#include "client/render/renderer.h"
#include "client/scenery/atmosphere.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"
#include "tools/bench/client/lands.h"

namespace {

// What each land costs, in a hidden window.
int MeasureLands(int argc, char* argv[]) {
  int runs = 5;
  uint32_t seed = 1;
  if ((argc > 2 && !absl::SimpleAtoi(argv[2], &runs)) || runs < 1 ||
      (argc > 3 && !absl::SimpleAtoi(argv[3], &seed))) {
    std::cerr << "usage: nanommo_client_bench lands [runs] [seed]\n";
    return 1;
  }
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("nanoMMO bench", 1280, 720,
                              nanommo::Window::Visibility::kHidden);
  if (!window.ok()) {
    std::cerr << "nanommo client bench: " << window.status() << "\n";
    return 1;
  }
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(nanommo::ContentFolder());
  if (!content.ok()) {
    std::cerr << "nanommo client bench: " << content.status() << "\n";
    return 1;
  }
  nanommo::MeasureLands(*content, seed, runs);
  return 0;
}

}  // namespace

// Fixed camera path around the island, without a frame rate limit.
int main(int argc, char* argv[]) {
  if (argc > 1 && std::string_view(argv[1]) == "lands") {
    return MeasureLands(argc, argv);
  }
  int frames = 1200;
  uint32_t seed = 1;
  if ((argc > 1 && !absl::SimpleAtoi(argv[1], &frames)) || frames < 1 ||
      (argc > 2 && !absl::SimpleAtoi(argv[2], &seed))) {
    std::cerr << "usage: nanommo_client_bench [frames] [seed] [results.json]\n"
                 "       nanommo_client_bench lands [runs] [seed]\n";
    return 1;
  }
  absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("nanoMMO bench", 1280, 720);
  if (!window.ok()) {
    std::cerr << "nanommo client bench: " << window.status() << "\n";
    return 1;
  }
  SetTargetFPS(0);
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(nanommo::ContentFolder());
  if (!content.ok()) {
    std::cerr << "nanommo client bench: " << content.status() << "\n";
    return 1;
  }
  // The round island, for comparison with earlier runs.
  const nanommo::Terrain terrain(seed, nanommo::PlainShape(content->world));
  nanommo::Renderer renderer(*content);
  renderer.set_terrain(terrain, 0);
  nanommo::FollowCamera camera;

  constexpr float kRadius = 80.0f;
  // Frames excluded while assets load and the GPU warms up.
  constexpr int kWarmUp = 60;
  const float step = 2.0f * std::numbers::pi_v<float> / frames;
  std::vector<double> times;
  int64_t draws = 0;
  int64_t triangles = 0;
  double last = GetTime();
  for (int frame = -kWarmUp; frame < frames && !(*window)->ShouldClose();
       ++frame) {
    const float angle = std::max(frame, 0) * step;
    const float x = kRadius * std::sin(angle);
    const float z = kRadius * std::cos(angle);
    // Turn with the path, to face the middle of the island.
    camera.Update({x, terrain.Height(x, z), z}, frame > 0 ? step : 0.0f, 0.0f,
                  0.0f, terrain, renderer.bulks(), 0.0f);
    renderer.set_camera(camera.camera());
    BeginDrawing();
    renderer.Draw();
    EndDrawing();
    const double now = GetTime();
    if (frame >= 0) {
      times.push_back((now - last) * 1000.0);
      draws += renderer.work().draws;
      triangles += renderer.work().triangles;
    }
    last = now;
  }

  std::vector<double> sorted = times;
  std::ranges::sort(sorted);
  const auto percentile = [&sorted](double share) {
    return sorted[static_cast<std::size_t>(share * (sorted.size() - 1))];
  };
  double total = 0.0;
  for (const double time : times) {
    total += time;
  }
  const double fps = 1000.0 * times.size() / total;
  std::cout << "frames: " << times.size() << "\n"
            << "frames per second: " << fps << "\n"
            << "frame time p50: " << percentile(0.5) << " ms\n"
            << "frame time p99: " << percentile(0.99) << " ms\n"
            << "draws a frame: " << draws / std::ssize(times) << "\n"
            << "triangles a frame: " << triangles / std::ssize(times) << "\n";
  if (argc > 3) {
    std::ofstream json(argv[3]);
    json << "{\"frames\": " << times.size() << ", \"fps\": " << fps
         << ", \"p50_ms\": " << percentile(0.5)
         << ", \"p99_ms\": " << percentile(0.99)
         << ", \"draws\": " << draws / std::ssize(times)
         << ", \"triangles\": " << triangles / std::ssize(times) << "}\n";
    if (!json) {
      std::cerr << "nanommo client bench: couldn't write " << argv[3] << "\n";
      return 1;
    }
  }
  return 0;
}
