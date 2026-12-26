#include "client/render/triangles.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

template <typename T>
T* Copy(const std::vector<T>& values) {
  // raylib's allocator, since UnloadMesh() frees it.
  T* copy = static_cast<T*>(MemAlloc(values.size() * sizeof(T)));
  std::ranges::copy(values, copy);
  return copy;
}

// Degrees. A hexagonal trunk is smooth, right angles stay sharp.
constexpr float kCrease = 66.0f;
// Meters. Vertices closer than this are merged.
constexpr float kWeld = 0.002f;

uint64_t PlaceOf(const float* at) {
  const auto part = [](float v) {
    return static_cast<uint64_t>(std::llround(v / kWeld) + (1 << 20)) &
           0x1FFFFF;
  };
  return part(at[0]) << 42 | part(at[1]) << 21 | part(at[2]);
}

// Angle at a vertex in radians, the weight of its face's normal.
float AngleAt(const float* vertices, int corner) {
  const int first = corner - corner % 3;
  const auto at = [&](int i) {
    const float* v = vertices + 3 * (first + (corner % 3 + i) % 3);
    return Vector3{v[0], v[1], v[2]};
  };
  const Vector3 one = Vector3Subtract(at(1), at(0));
  const Vector3 other = Vector3Subtract(at(2), at(0));
  return Vector3Angle(one, other);
}

// Maximum sum of channel differences, of 765, for blending two colors.
constexpr int kOnePaint = 96;

// In meters over the ground, up to where a corner has the ground's normal, and
// from where on it keeps its own.
constexpr float kBuried = 0.03f;
constexpr float kFree = 0.35f;

float PackNormal(Vector3 normal) {
  const float sum =
      std::abs(normal.x) + std::abs(normal.y) + std::abs(normal.z);
  float x = sum > 0.0f ? normal.x / sum : 0.0f;
  float y = sum > 0.0f ? normal.y / sum : 1.0f;
  if (normal.z < 0.0f) {
    const float folded = (1.0f - std::abs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
    y = (1.0f - std::abs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
    x = folded;
  }
  // Quantized to [1, 4095], since 0 means no smooth normal.
  const auto step = [](float v) {
    return 1.0f + std::round((0.5f * v + 0.5f) * 4094.0f);
  };
  return step(x) * 4096.0f + step(y);
}

Vector3 UnpackNormal(float code) {
  const float x = (std::floor(code / 4096.0f) - 1.0f) / 2047.0f - 1.0f;
  const float y = (std::fmod(code, 4096.0f) - 1.0f) / 2047.0f - 1.0f;
  Vector3 normal{x, y, 1.0f - std::abs(x) - std::abs(y)};
  if (normal.z < 0.0f) {
    normal.x = (1.0f - std::abs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
    normal.y = (1.0f - std::abs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
  }
  return Vector3Normalize(normal);
}

}  // namespace

void PackRounded(Vector3 normal, Color color, bool sheen, float* packed) {
  packed[0] = PackNormal(normal) * (sheen ? -1.0f : 1.0f);
  packed[1] = static_cast<float>(color.r * 65536 + color.g * 256 + color.b);
}

void PackGrounded(Vector3 normal, Color ground, float over, float* packed) {
  const int height =
      std::clamp(static_cast<int>(std::lround((over + 0.5f) * 40.0f)), 0, 255);
  packed[0] = PackNormal(normal);
  packed[1] = -static_cast<float>(1 + height * 65536 + (ground.r >> 3) * 2048 +
                                  (ground.g >> 2) * 32 + (ground.b >> 3));
}

float TintRounded(float packed, Color tint) {
  const int code = static_cast<int>(packed);
  const Color tinted = ColorTint({static_cast<unsigned char>(code >> 16),
                                  static_cast<unsigned char>(code >> 8 & 0xFF),
                                  static_cast<unsigned char>(code & 0xFF), 255},
                                 tint);
  return static_cast<float>(tinted.r * 65536 + tinted.g * 256 + tinted.b);
}

void RoundNormals(Mesh* mesh) {
  if (mesh->indices != nullptr || mesh->normals == nullptr ||
      mesh->texcoords2 != nullptr || mesh->vertexCount % 3 != 0) {
    return;
  }
  const int count = mesh->vertexCount;
  std::vector<std::pair<uint64_t, int>> placed(count);
  std::vector<float> angles(count);
  for (int i = 0; i < count; ++i) {
    placed[i] = {PlaceOf(mesh->vertices + 3 * i), i};
    angles[i] = AngleAt(mesh->vertices, i);
  }
  std::ranges::sort(placed);
  const float alike = std::cos(kCrease * DEG2RAD);
  const auto normal = [&](int i) {
    const float* n = mesh->normals + 3 * i;
    return Vector3{n[0], n[1], n[2]};
  };
  const auto color = [&](int i) {
    const unsigned char* c = mesh->colors + 4 * i;
    return mesh->colors != nullptr ? Color{c[0], c[1], c[2], c[3]} : WHITE;
  };
  mesh->texcoords2 = static_cast<float*>(
      MemAlloc(static_cast<unsigned int>(2 * count * sizeof(float))));
  for (int from = 0; from < count;) {
    int to = from;
    while (to < count && placed[to].first == placed[from].first) {
      ++to;
    }
    for (int k = from; k < to; ++k) {
      const int corner = placed[k].second;
      const Vector3 own = normal(corner);
      const Color paint = color(corner);
      Vector3 sum{0.0f, 0.0f, 0.0f};
      Vector3 mixed{0.0f, 0.0f, 0.0f};
      float weight = 0.0f;
      for (int other = from; other < to; ++other) {
        const int theirs = placed[other].second;
        if (Vector3DotProduct(own, normal(theirs)) < alike) {
          continue;
        }
        sum = Vector3Add(sum, Vector3Scale(normal(theirs), angles[theirs]));
        const Color c = color(theirs);
        if (c.a == paint.a && std::abs(c.r - paint.r) +
                                      std::abs(c.g - paint.g) +
                                      std::abs(c.b - paint.b) <=
                                  kOnePaint) {
          mixed = Vector3Add(mixed, Vector3Scale({static_cast<float>(c.r),
                                                  static_cast<float>(c.g),
                                                  static_cast<float>(c.b)},
                                                 angles[theirs]));
          weight += angles[theirs];
        }
      }
      const bool some = Vector3LengthSqr(sum) > 1e-12f;
      const Color blended =
          weight > 0.0f
              ? Color{static_cast<unsigned char>(std::lround(mixed.x / weight)),
                      static_cast<unsigned char>(std::lround(mixed.y / weight)),
                      static_cast<unsigned char>(std::lround(mixed.z / weight)),
                      paint.a}
              : paint;
      PackRounded(some ? Vector3Normalize(sum) : own, blended, false,
                  mesh->texcoords2 + 2 * corner);
    }
    from = to;
  }
}

Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c) {
  return Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
}

void AddFacing(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
               Vector3 inside, Color color,
               const std::array<Vector2, 3>& grain) {
  const Vector3 middle =
      Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
  Face face{.a = a, .b = b, .c = c, .color = color, .grain = grain};
  if (Vector3DotProduct(FaceNormal(a, b, c), Vector3Subtract(middle, inside)) <
      0.0f) {
    std::swap(face.b, face.c);
    std::swap(face.grain[1], face.grain[2]);
  }
  faces.push_back(face);
}

void Triangles::Add(Vector3 a, Vector3 b, Vector3 c, Color color) {
  const Vector3 normal = FaceNormal(a, b, c);
  for (const Vector3& corner : {a, b, c}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  }
}

void Triangles::Add(Vector3 a, Vector3 b, Vector3 c, Color color,
                    const Ball& ball) {
  balls_.emplace_back(3 * size(), ball);
  Add(a, b, c, color);
}

void Triangles::Add(const std::array<Vector3, 3>& corners,
                    const std::array<Vector3, 3>& normals,
                    const std::array<Color, 3>& colors) {
  for (std::size_t i = 0; i < 3; ++i) {
    positions_.insert(positions_.end(),
                      {corners[i].x, corners[i].y, corners[i].z});
    normals_.insert(normals_.end(), {normals[i].x, normals[i].y, normals[i].z});
    colors_.insert(colors_.end(),
                   {colors[i].r, colors[i].g, colors[i].b, colors[i].a});
  }
}

std::array<Vector3, 3> Triangles::Corners(int triangle) const {
  std::array<Vector3, 3> corners;
  for (int k = 0; k < 3; ++k) {
    const float* at =
        &positions_[9 * static_cast<std::size_t>(triangle) + 3 * k];
    corners.at(k) = {at[0], at[1], at[2]};
  }
  return corners;
}

Color Triangles::ColorOf(int triangle) const {
  const unsigned char* color =
      &colors_[12 * static_cast<std::size_t>(triangle)];
  return {color[0], color[1], color[2], color[3]};
}

void Triangles::Bury(int triangle, const std::array<Ground, 3>& grounds) {
  grounds_.emplace_back(3 * triangle, grounds);
}

void Triangles::Grain(const std::array<Vector2, 3>& grain) {
  grains_.emplace_back(3 * (size() - 1), grain);
}

BoundingBox Triangles::Box(int first, int count) const {
  const Vector3 any = Corners(first)[0];
  BoundingBox box = {any, any};
  for (int triangle = first; triangle < first + count; ++triangle) {
    for (const Vector3& corner : Corners(triangle)) {
      box.min = Vector3Min(box.min, corner);
      box.max = Vector3Max(box.max, corner);
    }
  }
  return box;
}

void FreeCopies(Mesh* mesh) {
  const auto free = [](auto*& copy) {
    MemFree(copy);
    copy = nullptr;
  };
  free(mesh->vertices);
  free(mesh->normals);
  free(mesh->colors);
  free(mesh->tangents);
  free(mesh->texcoords);
  free(mesh->texcoords2);
}

void Triangles::Prepare() { extras_.resize(colors_.size()); }

void Triangles::Light(int corner, float lamp, float shut) {
  extras_[4 * static_cast<std::size_t>(corner)] = lamp;
  extras_[4 * static_cast<std::size_t>(corner) + 1] = shut;
}

void Triangles::Sway(int corner, Vector2 most) {
  extras_[4 * static_cast<std::size_t>(corner) + 2] = most.x;
  extras_[4 * static_cast<std::size_t>(corner) + 3] = most.y;
}

Mesh Triangles::Upload() const {
  Mesh mesh{};
  mesh.triangleCount = size();
  mesh.vertexCount = 3 * size();
  mesh.vertices = Copy(positions_);
  mesh.normals = Copy(normals_);
  mesh.colors = Copy(colors_);
  if (!extras_.empty()) {
    std::vector<float> extras = extras_;
    extras.resize(colors_.size());
    mesh.tangents = Copy(extras);
  }
  RoundNormals(&mesh);
  for (const auto& [first, ball] : balls_) {
    for (int i = first; i < first + 3; ++i) {
      const float* at = mesh.vertices + 3 * i;
      const Vector3 out =
          Vector3Normalize(Vector3Subtract({at[0], at[1], at[2]}, ball.middle));
      PackRounded(out, ball.color, false, mesh.texcoords2 + 2 * i);
    }
  }
  for (const auto& [first, grounds] : grounds_) {
    for (int k = 0; k < 3; ++k) {
      const Ground& ground = grounds.at(k);
      float* packed = mesh.texcoords2 + 2 * (first + k);
      const float share =
          std::clamp((kFree - ground.over) / (kFree - kBuried), 0.0f, 1.0f);
      PackGrounded(Vector3Normalize(Vector3Lerp(
                       UnpackNormal(std::abs(packed[0])), ground.up, share)),
                   ground.color, ground.over, packed);
    }
  }
  UploadMesh(&mesh, false);
  if (!grains_.empty()) {
    std::vector<float> placed(
        2 * (static_cast<std::size_t>(grains_.back().first) + 3));
    for (const auto& [first, grain] : grains_) {
      for (std::size_t k = 0; k < 3; ++k) {
        placed[2 * (first + k)] = grain[k].x;
        placed[2 * (first + k) + 1] = grain[k].y;
      }
    }
    // Not by UploadMesh(), which reads one for each vertex.
    constexpr int kPlace = RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD;
    rlEnableVertexArray(mesh.vaoId);
    mesh.vboId[kPlace] = rlLoadVertexBuffer(
        placed.data(), static_cast<int>(placed.size() * sizeof(float)), false);
    rlSetVertexAttribute(kPlace, 2, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(kPlace);
    rlDisableVertexArray();
    mesh.texcoords = Copy(placed);
  }
  return mesh;
}

}  // namespace nanommo
