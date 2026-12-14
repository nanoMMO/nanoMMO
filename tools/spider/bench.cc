// What the game's spiders cost the client a frame, as the client walks them:
// a crowd of spiders following figures round in circles, at 60 frames a
// second, of which the nearest eight walk.
//   nanommo_spider_bench <policy.json> [spiders]

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <fstream>
#include <iostream>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include "absl/strings/numbers.h"
#include "client/animator.h"
#include "client/spiders.h"

int main(int argc, char** argv) {
  int count = 16;
  if (argc < 2 || (argc > 2 && !absl::SimpleAtoi(argv[2], &count)) ||
      count < 1) {
    std::cerr << "usage: nanommo_spider_bench <policy.json> [spiders]\n";
    return 2;
  }
  std::ifstream file(argv[1]);
  std::stringstream json;
  json << file.rdbuf();
  nanommo::Spiders spiders(json.str());

  // Each walks at the monsters' 1.8 m/s on a circle of its own, the first
  // 3 m round the camera and the others further out.
  std::vector<nanommo::Figure> figures(count);
  for (int i = 0; i < count; ++i) {
    figures[i].id = static_cast<uint32_t>(i + 1);
    figures[i].spider = true;
  }
  constexpr float kFrame = 1.0f / 60;
  constexpr int kWarmUp = 120;
  constexpr int kFrames = 60 * 30;
  std::vector<double> times;
  for (int frame = -kWarmUp; frame < kFrames; ++frame) {
    const float t = static_cast<float>(frame + kWarmUp) * kFrame;
    for (int i = 0; i < count; ++i) {
      const float radius = 3.0f + 2.0f * static_cast<float>(i);
      const float angle = 1.8f * t / radius + static_cast<float>(i);
      figures[i].position = {radius * std::sin(angle), 0.0f,
                             radius * std::cos(angle)};
      // It faces the way it goes round.
      figures[i].yaw = angle + std::numbers::pi_v<float> / 2;
    }
    const auto start = std::chrono::steady_clock::now();
    spiders.Update(figures, kFrame, {0.0f, 0.0f, 0.0f});
    const std::chrono::duration<double, std::milli> took =
        std::chrono::steady_clock::now() - start;
    if (frame >= 0) times.push_back(took.count());
  }
  std::ranges::sort(times);
  const auto percentile = [&times](double share) {
    return times[static_cast<std::size_t>(share * (times.size() - 1))];
  };
  double total = 0.0;
  for (const double time : times) total += time;
  const double mean = total / static_cast<double>(times.size());
  std::cout << std::format(
      "spiders {}, walking {}\n"
      "a frame      mean {:.2f} ms   p50 {:.2f} ms   p99 {:.2f} ms\n"
      "a spider     {:.3f} ms a frame, {:.1f}% of a frame at 60 fps\n",
      count, spiders.walking(), mean, percentile(0.5), percentile(0.99),
      mean / spiders.walking(), 100.0 * mean / spiders.walking() / 16.667);
  return 0;
}
