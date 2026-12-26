#include "client/ui/looks/pointers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"

#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"

namespace nanommo::looks {

namespace {

constexpr float kBox = 100.0f;
// Space around the box for the outline.
constexpr float kMargin = 6.0f;
constexpr float kOutline = 6.0f;
// Samples per pixel along each axis.
constexpr int kSamples = 4;

struct Cut {
  ImU32 color;
  const char* path;
};

/// In a box of 100 x 100. Later cuts are on top.
struct Block {
  ImVec2 hot;
  std::vector<Cut> cuts;
  float degrees = 0.0f;
};

Block Stretch(float degrees) {
  return {{50.0f, 50.0f},
          {{kChalk,
            "M 5 50 L 29 27 L 29 43 L 71 43 L 71 27 L 95 50 L 71 73 L 71 57 "
            "L 29 57 L 29 73 Z"},
           {kAsh, "M 5 50 L 95 50 L 71 73 L 71 57 L 29 57 L 29 73 Z"}},
          degrees};
}

const std::array<Block, kPointers>& Blocks() {
  static const absl::NoDestructor<std::array<Block, kPointers>> blocks({
      // kArrow
      Block{{7.0f, 5.0f},
            {{kChalk, "M 7 5 L 77 50 L 45 57 L 28 86 Z"},
             {kAsh, "M 7 5 L 45 57 L 28 86 Z"}}},
      // kHand
      Block{{31.0f, 5.0f},
            {{kChalk,
              "M 25 9 C 26 4 36 4 38 9 L 41 41 L 71 45 C 80 47 83 52 82 60 "
              "L 77 80 L 74 93 L 38 93 L 35 82 L 14 60 C 9 54 15 46 22 50 "
              "L 29 55 Z"},
             {kAsh, "M 38 93 L 35 82 L 76 82 L 74 93 Z"},
             {kSoot, "M 52 42 L 56 43 L 55 61 L 51 61 Z"},
             {kSoot, "M 66 44 L 70 45 L 68 62 L 64 62 Z"}}},
      // kSword
      Block{{5.0f, 5.0f},
            {{kChalk, "M 5 5 L 24 11 L 65 52 L 52 65 L 11 24 Z"},
             {kAsh, "M 5 5 L 58.5 58.5 L 52 65 L 11 24 Z"},
             {kChalk, "M 67 74 L 74 67 L 87 80 L 80 87 Z"},
             {kVermilion, "M 74 43 L 81 50 L 50 81 L 43 74 Z"},
             {kVermilion, "M 80 87 L 87 80 L 95 86 L 94 94 L 86 95 Z"}}},
      // kTalk
      Block{{7.0f, 5.0f},
            {{kChalk, "M 7 5 L 57 37 L 34 42 L 22 63 Z"},
             {kAsh, "M 7 5 L 34 42 L 22 63 Z"},
             {kChalk,
              "M 44 54 L 94 50 L 96 82 L 66 84 L 54 97 L 54 85 L 45 85 Z"},
             {kSoot, "M 55 65 L 62 65 L 62 73 L 55 73 Z"},
             {kSoot, "M 67 64 L 74 64 L 74 72 L 67 72 Z"},
             {kSoot, "M 79 63 L 86 63 L 86 71 L 79 71 Z"}}},
      // kBeam
      Block{{50.0f, 50.0f},
            {{kChalk,
              "M 34 12 L 48 16 L 50 17 L 52 16 L 66 12 L 66 20 L 54 24 "
              "L 54 76 L 66 80 L 66 88 L 52 84 L 50 83 L 48 84 L 34 88 "
              "L 34 80 L 46 76 L 46 24 L 34 20 Z"}}},
      Stretch(0.0f),
      Stretch(90.0f),
      Stretch(-45.0f),
      Stretch(45.0f),
      // kMove
      Block{{50.0f, 50.0f},
            {{kChalk,
              "M 50 4 L 66 23 L 55 23 L 55 45 L 77 45 L 77 34 L 96 50 "
              "L 77 66 L 77 55 L 55 55 L 55 77 L 66 77 L 50 96 L 34 77 "
              "L 45 77 L 45 55 L 23 55 L 23 66 L 4 50 L 23 34 L 23 45 "
              "L 45 45 L 45 23 L 34 23 Z"}}},
      // kForbidden
      Block{{50.0f, 50.0f},
            {{kVermilion,
              "M 35 12 L 66 13 L 88 35 L 87 66 L 65 88 L 34 87 L 12 65 "
              "L 13 34 Z"},
             {kChalk, "M 26 42 L 75 41 L 75 57 L 25 59 Z"}}},
  });
  return *blocks;
}

bool Inside(const Path& path, ImVec2 at) {
  bool inside = false;
  for (std::size_t i = 0, j = path.size() - 1; i < path.size(); j = i++) {
    const ImVec2 a = path[i];
    const ImVec2 b = path[j];
    if ((a.y > at.y) != (b.y > at.y) &&
        at.x < (b.x - a.x) * (at.y - a.y) / (b.y - a.y) + a.x) {
      inside = !inside;
    }
  }
  return inside;
}

bool Near(const Path& path, ImVec2 at, float reach) {
  for (std::size_t i = 0, j = path.size() - 1; i < path.size(); j = i++) {
    const ImVec2 along{path[i].x - path[j].x, path[i].y - path[j].y};
    const ImVec2 to{at.x - path[j].x, at.y - path[j].y};
    const float length = along.x * along.x + along.y * along.y;
    const float share =
        std::clamp((to.x * along.x + to.y * along.y) / std::max(length, 1e-6f),
                   0.0f, 1.0f);
    const float x = to.x - share * along.x;
    const float y = to.y - share * along.y;
    if (x * x + y * y < reach * reach) {
      return true;
    }
  }
  return false;
}

struct Shape {
  ImU32 color;
  Path path;
};

/// 0 outside of the outline.
ImU32 ColorAt(const std::vector<Shape>& shapes, ImVec2 at) {
  for (auto shape = shapes.rbegin(); shape != shapes.rend(); ++shape) {
    if (Inside(shape->path, at)) {
      return shape->color;
    }
  }
  return std::ranges::any_of(shapes,
                             [at](const Shape& shape) {
                               return Near(shape.path, at, kOutline);
                             })
             ? kSoot
             : 0;
}

}  // namespace

PointerPicture DrawPointer(Pointer pointer, int side) {
  const Block& block = Blocks().at(static_cast<std::size_t>(pointer));
  const ImVec2 middle{kBox / 2.0f, kBox / 2.0f};
  std::vector<Shape> shapes;
  shapes.reserve(block.cuts.size());
  for (const Cut& cut : block.cuts) {
    shapes.push_back(
        {cut.color,
         Turned(Drawn(cut.path), middle,
                block.degrees * std::numbers::pi_v<float> / 180.0f)});
  }

  const float unit = (kBox + 2.0f * kMargin) / static_cast<float>(side);
  PointerPicture picture{
      .side = side,
      .hot_x = static_cast<int>((block.hot.x + kMargin) / unit),
      .hot_y = static_cast<int>((block.hot.y + kMargin) / unit),
      .rgba = {}};
  picture.rgba.reserve(static_cast<std::size_t>(side) *
                       static_cast<std::size_t>(side) * 4);
  constexpr int kAll = kSamples * kSamples;
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      std::array<float, 3> sum{};
      int covered = 0;
      for (int sample = 0; sample < kAll; ++sample) {
        const auto place = [unit](int pixel, int step) {
          return (static_cast<float>(pixel) +
                  (static_cast<float>(step) + 0.5f) / kSamples) *
                     unit -
                 kMargin;
        };
        const ImU32 color = ColorAt(
            shapes, {place(x, sample % kSamples), place(y, sample / kSamples)});
        if (color == 0) {
          continue;
        }
        ++covered;
        const ImVec4 ink = ImGui::ColorConvertU32ToFloat4(color);
        sum[0] += ink.x;
        sum[1] += ink.y;
        sum[2] += ink.z;
      }
      const float share = 255.0f / static_cast<float>(std::max(covered, 1));
      for (const float part : sum) {
        picture.rgba.push_back(static_cast<uint8_t>(std::lround(part * share)));
      }
      picture.rgba.push_back(static_cast<uint8_t>(covered * 255 / kAll));
    }
  }
  return picture;
}

}  // namespace nanommo::looks
