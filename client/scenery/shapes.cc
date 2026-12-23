#include "client/scenery/shapes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

Vector3 Middle(const std::vector<Vector3>& low,
               const std::vector<Vector3>& high) {
  Vector3 sum{};
  for (const std::vector<Vector3>* corners : {&low, &high}) {
    for (const Vector3& corner : *corners) {
      sum = Vector3Add(sum, corner);
    }
  }
  return Vector3Scale(sum, 1.0f / static_cast<float>(low.size() + high.size()));
}

}  // namespace

Frame FrameAt(Vector3 origin, float yaw) {
  return {.origin = origin,
          .right = {std::cos(yaw), 0.0f, std::sin(yaw)},
          .ahead = {std::sin(yaw), 0.0f, -std::cos(yaw)}};
}

Color Shade(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(
        std::clamp(static_cast<float>(value) * shade, 0.0f, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

Color ColorOf(uint32_t rgba, unsigned char alpha) {
  Color color = GetColor(rgba);
  color.a = alpha;
  return color;
}

float Roll(uint32_t seed, int i, int die) {
  return static_cast<float>(Hash(seed, i, die) & 0xffff) / 65535.0f;
}

Color Stone(Color color, uint32_t seed, int i) {
  return Shade(color, 0.86f + 0.26f * Roll(seed, i, 7));
}

void AddSolid(std::vector<Face>& faces, const std::vector<Vector3>& low,
              const std::vector<Vector3>& high, Color sides, Color top,
              bool bottom) {
  // Wound alike all round and turned together, as a thin slab that's twisted
  // leaves its middle on the wrong side of some of its faces.
  const std::size_t first = faces.size();
  const std::size_t count = low.size();
  const auto add = [&](Vector3 a, Vector3 b, Vector3 c, Color color) {
    faces.push_back({.a = a, .b = b, .c = c, .color = color});
  };
  for (std::size_t k = 0; k < count; ++k) {
    const std::size_t next = (k + 1) % count;
    add(low[k], low[next], high[next], sides);
    add(low[k], high[next], high[k], sides);
  }
  for (std::size_t k = 1; k + 1 < count; ++k) {
    add(high[0], high[k], high[k + 1], top);
    if (bottom) {
      add(low[0], low[k + 1], low[k], sides);
    }
  }
  const Vector3 inside = Middle(low, high);
  float volume = 0.0f;
  for (std::size_t k = first; k < faces.size(); ++k) {
    const Face& face = faces[k];
    volume +=
        Vector3DotProduct(Vector3Subtract(face.a, inside),
                          Vector3CrossProduct(Vector3Subtract(face.b, inside),
                                              Vector3Subtract(face.c, inside)));
  }
  if (volume < 0.0f) {
    for (std::size_t k = first; k < faces.size(); ++k) {
      std::swap(faces[k].b, faces[k].c);
    }
  }
}

void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color color) {
  AddBox(faces, frame, low, high, color, color);
}

void AddBox(std::vector<Face>& faces, const Frame& frame, Vector3 low,
            Vector3 high, Color sides, Color top) {
  const auto ring = [&](float y) {
    return std::vector<Vector3>{
        frame.At(low.x, y, low.z), frame.At(high.x, y, low.z),
        frame.At(high.x, y, high.z), frame.At(low.x, y, high.z)};
  };
  AddSolid(faces, ring(low.y), ring(high.y), sides, top);
}

void AddBar(std::vector<Face>& faces, Vector3 from, Vector3 to, float half,
            Color color) {
  const Vector3 along = Vector3Normalize(Vector3Subtract(to, from));
  Vector3 side = Vector3CrossProduct(along, {0.0f, 1.0f, 0.0f});
  if (Vector3Length(side) < 0.1f) {
    side = Vector3CrossProduct(along, {1.0f, 0.0f, 0.0f});
  }
  side = Vector3Scale(Vector3Normalize(side), half);
  const Vector3 other =
      Vector3Scale(Vector3Normalize(Vector3CrossProduct(side, along)), half);
  const auto ring = [&](Vector3 at) {
    return std::vector<Vector3>{
        Vector3Add(Vector3Add(at, side), other),
        Vector3Add(Vector3Subtract(at, side), other),
        Vector3Subtract(Vector3Subtract(at, side), other),
        Vector3Subtract(Vector3Add(at, side), other)};
  };
  AddSolid(faces, ring(from), ring(to), color, color);
}

std::vector<Vector3> Around(const Frame& frame, Vector3 middle, float radius,
                            int sides, float turn) {
  std::vector<Vector3> corners;
  corners.reserve(sides);
  for (int k = 0; k < sides; ++k) {
    const float angle = turn + kTurn * static_cast<float>(k) / sides;
    corners.push_back(frame.At(middle.x + radius * std::cos(angle), middle.y,
                               middle.z + radius * std::sin(angle)));
  }
  return corners;
}

void AddCone(std::vector<Face>& faces, const Frame& frame, Vector3 base,
             float radius, float height, int sides, float turn, Color color,
             Color under) {
  const std::vector<Vector3> rim = Around(frame, base, radius, sides, turn);
  const Vector3 tip = frame.At(base.x, base.y + height, base.z);
  const Vector3 middle = frame.At(base.x, base.y + height / 3.0f, base.z);
  for (int k = 0; k < sides; ++k) {
    const Vector3& from = rim[k];
    const Vector3& to = rim[(k + 1) % sides];
    AddFacing(faces, from, to, tip, middle, Shade(color, k % 2 ? 0.92f : 1.0f));
  }
  const Vector3 centre = frame.At(base.x, base.y, base.z);
  const Vector3 above = frame.At(base.x, base.y + 1.0f, base.z);
  for (int k = 0; k < sides; ++k) {
    AddFacing(faces, centre, rim[k], rim[(k + 1) % sides], above, under);
  }
}

void AddKnob(std::vector<Face>& faces, Vector3 at, float radius, Color color) {
  const std::array<Vector3, 6> tips = {
      Vector3{at.x + radius, at.y, at.z}, Vector3{at.x - radius, at.y, at.z},
      Vector3{at.x, at.y + radius, at.z}, Vector3{at.x, at.y - radius, at.z},
      Vector3{at.x, at.y, at.z + radius}, Vector3{at.x, at.y, at.z - radius}};
  for (const int x : {0, 1}) {
    for (const int y : {2, 3}) {
      for (const int z : {4, 5}) {
        AddFacing(faces, tips[x], tips[y], tips[z], at,
                  Shade(color, y == 2 ? 1.06f : 0.86f));
      }
    }
  }
}

void AddSector(std::vector<Face>& faces, const Frame& frame, float from,
               float to, float inner, float outer, float low, float high,
               Color sides, Color top) {
  const auto ring = [&](float y) {
    return std::vector<Vector3>{
        frame.At(inner * std::cos(from), y, inner * std::sin(from)),
        frame.At(outer * std::cos(from), y, outer * std::sin(from)),
        frame.At(outer * std::cos(to), y, outer * std::sin(to)),
        frame.At(inner * std::cos(to), y, inner * std::sin(to))};
  };
  AddSolid(faces, ring(low), ring(high), sides, top);
}

void AddTurned(std::vector<Face>& faces, Vector3 from, Vector3 to,
               std::span<const float> radii, int sides, Vector3 up, float flat,
               Color color) {
  const Vector3 way = Vector3Subtract(to, from);
  const Vector3 along = Vector3Normalize(way);
  Vector3 across = Vector3CrossProduct(up, along);
  if (Vector3Length(across) < 1e-3f) {
    across = Vector3CrossProduct({1.0f, 0.0f, 0.0f}, along);
  }
  if (Vector3Length(across) < 1e-3f) {
    across = Vector3CrossProduct({0.0f, 0.0f, 1.0f}, along);
  }
  across = Vector3Normalize(across);
  const Vector3 deep = Vector3CrossProduct(along, across);
  const std::size_t last = radii.size() > 1 ? radii.size() - 1 : 1;
  const auto middle = [&](std::size_t ring) {
    return Vector3Add(from, Vector3Scale(way, static_cast<float>(ring) /
                                                  static_cast<float>(last)));
  };
  const auto corner = [&](std::size_t ring, int k) {
    const float turn = kTurn * (static_cast<float>(k % sides) + 0.5f) /
                       static_cast<float>(sides);
    const float radius = radii[std::min(ring, radii.size() - 1)];
    return Vector3Add(
        middle(ring),
        Vector3Add(Vector3Scale(across, radius * std::cos(turn)),
                   Vector3Scale(deep, flat * radius * std::sin(turn))));
  };
  for (std::size_t ring = 0; ring < last; ++ring) {
    const Vector3 inside = Vector3Lerp(middle(ring), middle(ring + 1), 0.5f);
    for (int k = 0; k < sides; ++k) {
      const Vector3 a = corner(ring, k);
      const Vector3 b = corner(ring, k + 1);
      const Vector3 c = corner(ring + 1, k + 1);
      const Vector3 d = corner(ring + 1, k);
      if (Vector3Distance(a, b) > 1e-4f) {
        AddFacing(faces, a, b, c, inside, color);
      }
      if (Vector3Distance(c, d) > 1e-4f) {
        AddFacing(faces, a, c, d, inside, color);
      }
    }
  }
  for (const std::size_t end : {std::size_t{0}, last}) {
    if (radii[std::min(end, radii.size() - 1)] < 1e-3f) {
      continue;
    }
    const Vector3 inside = middle(end == 0 ? 1 : last - 1);
    for (int k = 1; k + 1 < sides; ++k) {
      AddFacing(faces, corner(end, 0), corner(end, k), corner(end, k + 1),
                inside, color);
    }
  }
}

void AddOval(std::vector<Face>& faces, Vector3 at, Vector3 size, int sides,
             Color color) {
  const int rings = std::max(2, sides / 2);
  const auto corner = [&](int ring, int k) {
    const float down = kTurn / 2.0f * static_cast<float>(ring) / rings;
    const float turn = kTurn * (static_cast<float>(k % sides) + 0.5f) /
                       static_cast<float>(sides);
    return Vector3{at.x + size.x * std::sin(down) * std::cos(turn),
                   at.y + size.y * std::cos(down),
                   at.z + size.z * std::sin(down) * std::sin(turn)};
  };
  for (int ring = 0; ring < rings; ++ring) {
    for (int k = 0; k < sides; ++k) {
      if (ring > 0) {
        AddFacing(faces, corner(ring, k), corner(ring, k + 1),
                  corner(ring + 1, k), at, color);
      }
      if (ring + 1 < rings) {
        AddFacing(faces, corner(ring, k + 1), corner(ring + 1, k + 1),
                  corner(ring + 1, k), at, color);
      }
    }
  }
}

float HighestOver(const std::vector<Face>& faces, float x, float z,
                  float none) {
  float highest = none;
  bool found = false;
  for (const Face& face : faces) {
    const float ax = face.a.x - face.c.x;
    const float az = face.a.z - face.c.z;
    const float bx = face.b.x - face.c.x;
    const float bz = face.b.z - face.c.z;
    const float area = ax * bz - az * bx;
    if (std::abs(area) < 1e-6f) {
      continue;
    }
    const float px = x - face.c.x;
    const float pz = z - face.c.z;
    const float a = (px * bz - pz * bx) / area;
    const float b = (ax * pz - az * px) / area;
    if (a < 0.0f || b < 0.0f || a + b > 1.0f) {
      continue;
    }
    const float y =
        face.c.y + a * (face.a.y - face.c.y) + b * (face.b.y - face.c.y);
    highest = found ? std::max(highest, y) : y;
    found = true;
  }
  return highest;
}

void AddPanel(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
              Vector3 d, Vector3 out, Color color) {
  const Vector3 middle =
      Vector3Scale(Vector3Add(Vector3Add(a, b), Vector3Add(c, d)), 0.25f);
  const Vector3 inside = Vector3Subtract(middle, out);
  AddFacing(faces, a, b, c, inside, color);
  AddFacing(faces, a, c, d, inside, color);
}

}  // namespace nanommo
