#include "client/scenery/lobby.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "common/terrain/noise.h"
#include "server/world/field.h"

namespace nanommo {

namespace {

constexpr int kPixels = 256;
constexpr float kLift = 0.05f;
constexpr float kSunk = 0.5f;
constexpr float kPebbleTile = 2.5f;
constexpr float kStoneTile = 3.0f;
constexpr float kPlinth = 0.5f;
constexpr float kFlare = 1.3f;

float Roll(uint32_t seed, int i, int j) {
  return static_cast<float>(Hash(seed, i, j) & 0xffff) / 65535.0f;
}

Color Shaded(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(std::clamp(value * shade, 0.0f, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), 255};
}

Texture2D Load(std::vector<Color>& pixels) {
  Texture2D texture =
      LoadTextureFromImage({.data = pixels.data(),
                            .width = kPixels,
                            .height = kPixels,
                            .mipmaps = 1,
                            .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
  GenTextureMipmaps(&texture);
  SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
  return texture;
}

Texture2D Pebbles(Color color, uint32_t seed, int across) {
  std::vector<Color> pixels(kPixels * kPixels);
  const float cell = static_cast<float>(kPixels) / static_cast<float>(across);
  for (int y = 0; y < kPixels; ++y) {
    for (int x = 0; x < kPixels; ++x) {
      const float u = (static_cast<float>(x) + 0.5f) / cell;
      const float v = (static_cast<float>(y) + 0.5f) / cell;
      float nearest = 9.0f;
      float second = 9.0f;
      float tone = 1.0f;
      for (int j = static_cast<int>(v) - 1; j <= static_cast<int>(v) + 1; ++j) {
        for (int i = static_cast<int>(u) - 1; i <= static_cast<int>(u) + 1;
             ++i) {
          const int wrap_i = (i + across) % across;
          const int wrap_j = (j + across) % across;
          const float at_u =
              static_cast<float>(i) + 0.2f + 0.6f * Roll(seed, wrap_i, wrap_j);
          const float at_v = static_cast<float>(j) + 0.2f +
                             0.6f * Roll(seed + 1, wrap_i, wrap_j);
          const float from = std::hypot(u - at_u, v - at_v);
          if (from < nearest) {
            second = nearest;
            nearest = from;
            tone = 0.75f + 0.5f * Roll(seed + 2, wrap_i, wrap_j);
          } else if (from < second) {
            second = from;
          }
        }
      }
      const float dome = 1.15f - 0.55f * std::min(nearest, 1.0f);
      const float mortar =
          std::clamp((second - nearest - 0.05f) / 0.1f, 0.0f, 1.0f);
      const float grain = 0.94f + 0.12f * Roll(seed + 3, x, y);
      pixels[y * kPixels + x] =
          Shaded(color, std::lerp(0.4f, tone * dome, mortar) * grain);
    }
  }
  return Load(pixels);
}

Texture2D Stone(Color color, uint32_t seed) {
  constexpr int kCourses = 4;
  constexpr int kBlocks = 2;
  constexpr int kJoint = 3;
  std::vector<Color> pixels(kPixels * kPixels);
  const int tall = kPixels / kCourses;
  const int wide = kPixels / kBlocks;
  for (int y = 0; y < kPixels; ++y) {
    const int course = y / tall;
    const int shift = course % 2 == 0 ? 0 : wide / 2;
    for (int x = 0; x < kPixels; ++x) {
      const int along = (x + shift) % kPixels;
      const int block = along / wide;
      const bool joint = along % wide < kJoint || y % tall < kJoint;
      const float tone = 0.85f + 0.3f * Roll(seed, block, course);
      const float grain = 0.9f + 0.2f * Roll(seed + 1, x, y);
      pixels[y * kPixels + x] = Shaded(color, (joint ? 0.55f : tone) * grain);
    }
  }
  return Load(pixels);
}

}  // namespace

Lobby::Lobby(const campus::Campus& campus, const Terrain& terrain)
    : built_(RoomOf(campus.lobby())) {
  const campus::Room& room = campus.lobby();
  float highest = std::numeric_limits<float>::lowest();
  float lowest = std::numeric_limits<float>::max();
  // The terrain's corners, by their number of cells from the middle, from the
  // first at or outside the room's near edge to the last within its far edge,
  // which keeps the loops' counters whole.
  const int first = static_cast<int>(std::floor(-room.size() / Terrain::kCell));
  const int last = static_cast<int>(std::floor(room.size() / Terrain::kCell));
  for (int across = first; across <= last; ++across) {
    const float x = static_cast<float>(across) * Terrain::kCell;
    for (int along = first; along <= last; ++along) {
      const float z = static_cast<float>(along) * Terrain::kCell;
      if (Inside(x, z)) {
        highest = std::max(highest, terrain.Height(x, z));
        lowest = std::min(lowest, terrain.Height(x, z));
      }
    }
  }
  if (highest < lowest) {
    highest = terrain.Height(0.0f, 0.0f);
    lowest = highest;
  }
  floor_ = highest + kLift;
  const float bottom = lowest - kSunk;
  const campus::RoomLook& look = campus.lobby_look();
  pebbles_ = Pebbles(GetColor(look.wall()), 11, 7);
  cobbles_ = Pebbles(GetColor(look.floor()), 23, 10);
  stone_ = Stone(GetColor(look.column()), 37);
  for (const Wall& wall : built_.walls) {
    const float dx = wall.to.x - wall.from.x;
    const float dz = wall.to.z - wall.from.z;
    const float length = std::hypot(dx, dz);
    const float yaw = std::atan2(-dz, dx) * RAD2DEG;
    const float middle_x = (wall.from.x + wall.to.x) / 2.0f;
    const float middle_z = (wall.from.z + wall.to.z) / 2.0f;
    const float apothem = std::hypot(middle_x, middle_z);
    cubes_.push_back({.position = {middle_x / 2.0f, (floor_ + bottom) / 2.0f,
                                   middle_z / 2.0f},
                      .size = {length, floor_ - bottom, apothem},
                      .yaw = yaw,
                      .texture = cobbles_,
                      .tile = kPebbleTile});
    const float top = floor_ + room.wall_height();
    cubes_.push_back(
        {.position = {middle_x, (top + bottom) / 2.0f, middle_z},
         .size = {length + wall.thickness, top - bottom, wall.thickness},
         .yaw = yaw,
         .texture = pebbles_,
         .tile = kPebbleTile});
  }
  const float shaft = std::max(room.column_height() - 2.0f * kPlinth, 0.0f);
  for (const Column& column : built_.columns) {
    const float width = 2.0f * column.radius;
    const float x = column.at.x;
    const float z = column.at.z;
    cubes_.push_back({.position = {x, floor_ + kPlinth / 2.0f, z},
                      .size = {width * kFlare, kPlinth, width * kFlare},
                      .texture = stone_,
                      .tile = kStoneTile});
    cubes_.push_back({.position = {x, floor_ + kPlinth + shaft / 2.0f, z},
                      .size = {width, shaft, width},
                      .shape = Shape::kDisc,
                      .texture = stone_,
                      .tile = kStoneTile});
    cubes_.push_back({.position = {x, floor_ + kPlinth * 1.5f + shaft, z},
                      .size = {width * kFlare, kPlinth, width * kFlare},
                      .texture = stone_,
                      .tile = kStoneTile});
  }
}

Lobby::~Lobby() {
  UnloadTexture(pebbles_);
  UnloadTexture(cobbles_);
  UnloadTexture(stone_);
}

bool Lobby::Inside(float x, float z) const {
  return !built_.walls.empty() &&
         std::ranges::all_of(built_.walls, [x, z](const Wall& wall) {
           const float middle_x = (wall.from.x + wall.to.x) / 2.0f;
           const float middle_z = (wall.from.z + wall.to.z) / 2.0f;
           return x * middle_x + z * middle_z <=
                  middle_x * middle_x + middle_z * middle_z;
         });
}

}  // namespace nanommo
