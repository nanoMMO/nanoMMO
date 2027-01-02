#include "client/scenery/castle/cave.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

class CaveBuilder {
 public:
  CaveBuilder(Works& works, const Quarry& quarry, const CaveShape& shape,
              uint32_t seed)
      : works_(works), rock_(quarry.rock), shape_(shape), seed_(seed) {}

  void Build() {
    Ceiling();
    Walls();
    Stalactites();
    Rubble();
  }

 private:
  float Roll(int k, int die) const { return Dice(seed_, k, die); }

  Skin Shaded(int k, float least, float spread) const {
    Skin skin = rock_;
    skin.tint = Shade(rock_.tint, least + spread * Roll(k, 7));
    return skin;
  }

  // Meters to the closest wall.
  float Edge(float x, float z) const {
    const Rectangle& in = shape_.room;
    return std::max(std::min({x - in.x, in.x + in.width - x, z - in.y,
                              in.y + in.height - z}),
                    0.0f);
  }

  // Of the ceiling over a corner of the grid.
  float Over(int i, int j, float x, float z) const {
    constexpr float kRound = 5.0f;
    const float share = std::min(Edge(x, z) / kRound, 1.0f);
    const float arch = std::sqrt(share * (2.0f - share));
    return std::lerp(shape_.spring, shape_.crown, arch) -
           0.95f * Roll(97 * i + j, 11);
  }

  void Ceiling() {
    constexpr float kCell = 1.5f;
    const Rectangle& in = shape_.room;
    const int columns = static_cast<int>(std::ceil(in.width / kCell));
    const int rows = static_cast<int>(std::ceil(in.height / kCell));
    const auto at = [&](int i, int j) {
      const bool inner = i > 0 && j > 0 && i < columns && j < rows;
      const float off = inner ? 0.8f : 0.0f;
      const float x =
          in.x +
          in.width * static_cast<float>(i) / static_cast<float>(columns) +
          off * (Roll(97 * i + j, 12) - 0.5f);
      const float z =
          in.y + in.height * static_cast<float>(j) / static_cast<float>(rows) +
          off * (Roll(97 * i + j, 13) - 0.5f);
      return Vector3{x, Over(i, j, x, z), z};
    };
    for (int j = 0; j < rows; ++j) {
      for (int i = 0; i < columns; ++i) {
        const Skin skin = Shaded(97 * i + j, 0.8f, 0.25f);
        works_.main.AddFlat(at(i, j), at(i + 1, j), at(i + 1, j + 1),
                            {0, -1, 0}, skin);
        works_.main.AddFlat(at(i, j), at(i + 1, j + 1), at(i, j + 1),
                            {0, -1, 0}, skin);
      }
    }
  }

  // Seven-sided and a little crooked.
  void Boulder(Vector3 foot, float radius, float tall, int k) {
    std::vector<Ring> rings;
    const float lean_x = 0.4f * radius * (Roll(k, 21) - 0.5f);
    const float lean_z = 0.4f * radius * (Roll(k, 22) - 0.5f);
    for (const auto& [up, wide] :
         {Vector2{-0.1f, 0.92f}, Vector2{0.3f, 1.0f}, Vector2{0.68f, 0.76f},
          Vector2{1.0f, 0.3f}}) {
      const float out =
          radius * wide *
          (0.86f + 0.28f * Roll(k, 23 + static_cast<int>(10.0f * up)));
      rings.push_back(
          {{foot.x + lean_x * up, foot.y + tall * up, foot.z + lean_z * up},
           out,
           out * (0.8f + 0.35f * Roll(k, 41))});
    }
    AddLoft(works_.main, rings, 7, Shaded(k, 0.82f, 0.35f));
  }

  void Walls() {
    const Rectangle& in = shape_.room;
    constexpr float kFirst = 0.4f;
    constexpr float kApart = 1.35f;
    constexpr float kDoor = 2.7f;
    int k = 0;
    const auto line = [&](Vector2 from, Vector2 way, float length) {
      const int stones =
          static_cast<int>(std::ceil((length - kFirst) / kApart));
      for (int stone = 0; stone < stones; ++stone) {
        const float along = kFirst + kApart * static_cast<float>(stone);
        ++k;
        const Vector2 at{from.x + way.x * (along + Roll(k, 31) - 0.5f),
                         from.y + way.y * (along + Roll(k, 31) - 0.5f)};
        if (std::ranges::any_of(shape_.doors, [&](Vector2 door) {
              return Vector2Distance(door, at) < kDoor;
            })) {
          continue;
        }
        const float tall = 0.6f + 2.6f * Roll(k, 32) * Roll(k, 33);
        Boulder({at.x, shape_.floor, at.y}, 0.55f + 0.4f * Roll(k, 34), tall,
                k);
        // One over it breaks up the wall under the ceiling.
        if (Roll(k, 35) < 0.7f) {
          Boulder({at.x, shape_.floor + 1.2f + 1.4f * Roll(k, 36), at.y},
                  0.5f + 0.35f * Roll(k, 37), 1.6f, k + 500);
        }
      }
    };
    line({in.x, in.y}, {1, 0}, in.width);
    line({in.x, in.y + in.height}, {1, 0}, in.width);
    line({in.x, in.y}, {0, 1}, in.height);
    line({in.x + in.width, in.y}, {0, 1}, in.height);
  }

  void Stalactites() {
    const Rectangle& in = shape_.room;
    const int count = static_cast<int>(in.width * in.height / 7.0f);
    for (int k = 0; k < count; ++k) {
      const float x = in.x + in.width * (0.04f + 0.92f * Roll(k, 51));
      const float z = in.y + in.height * (0.04f + 0.92f * Roll(k, 52));
      const float top = std::lerp(shape_.spring, shape_.crown, 0.9f);
      const float long_way = std::min(0.5f + 1.7f * Roll(k, 53) * Roll(k, 54),
                                      top - shape_.floor - 3.1f);
      const float wide = 0.1f + 0.14f * long_way;
      AddLathe(works_.main, {x, top - long_way, z},
               std::vector<Vector2>{{0.0f, 0.0f},
                                    {0.35f * wide, 0.4f * long_way},
                                    {wide, long_way},
                                    {1.5f * wide, long_way + 0.6f}},
               6, false, Shaded(k, 0.9f, 0.3f));
    }
  }

  void Rubble() {
    const Rectangle& in = shape_.room;
    const int count = static_cast<int>(in.width * in.height / 5.0f);
    for (int k = 0; k < count; ++k) {
      const float x = in.x + in.width * Roll(k, 61);
      const float z = in.y + in.height * Roll(k, 62);
      const float size = 0.07f + 0.16f * Roll(k, 63) * Roll(k, 64);
      Boulder({x, shape_.floor, z}, size, 0.8f * size, k + 1000);
    }
  }

  Works& works_;
  const Skin& rock_;
  const CaveShape& shape_;
  uint32_t seed_;
};

}  // namespace

void AddCave(Works& works, const Quarry& quarry, const CaveShape& shape,
             uint32_t seed) {
  CaveBuilder(works, quarry, shape, seed).Build();
}

}  // namespace nanommo
