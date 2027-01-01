#include "client/render/triangles.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

#include <meshoptimizer.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/spread.h"

namespace nanommo {

namespace {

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

// Corners of a mesh by the place they share, in the order of the mesh.
class Joints {
 public:
  Joints(const float* vertices, int count)
      : starts_{0}, corners_(static_cast<std::size_t>(count)) {
    std::vector<uint64_t> places(corners_.size());
    std::vector<int> joints(corners_.size());
    // Open addressing. A slot has the first corner of a place, or -1.
    const std::size_t room = std::bit_ceil(2 * corners_.size() + 2);
    const int shift = 64 - std::countr_zero(room);
    std::vector<int> firsts(room, -1);
    for (int i = 0; i < count; ++i) {
      places[i] = PlaceOf(vertices + 3 * static_cast<std::size_t>(i));
      auto slot =
          static_cast<std::size_t>(places[i] * 0x9E3779B97F4A7C15U >> shift);
      while (firsts[slot] >= 0 && places[firsts[slot]] != places[i]) {
        slot = (slot + 1) & (room - 1);
      }
      if (firsts[slot] < 0) {
        firsts[slot] = i;
        joints[i] = size();
        starts_.push_back(0);
      } else {
        joints[i] = joints[firsts[slot]];
      }
      ++starts_[joints[i] + 1];
    }
    std::partial_sum(starts_.begin(), starts_.end(), starts_.begin());
    std::vector<int> next = starts_;
    for (int i = 0; i < count; ++i) {
      corners_[next[joints[i]]++] = i;
    }
  }

  int size() const { return static_cast<int>(starts_.size()) - 1; }
  std::span<const int> operator[](int joint) const {
    return std::span(corners_).subspan(starts_[joint],
                                       starts_[joint + 1] - starts_[joint]);
  }

 private:
  // Of each joint in corners_, and the end of the last.
  std::vector<int> starts_;
  std::vector<int> corners_;
};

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
// from where on it keeps its normal.
constexpr float kBuried = 0.03f;
constexpr float kFree = 0.35f;

float PackColor(Color color) {
  return static_cast<float>(color.r * 65536 + color.g * 256 + color.b);
}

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

// Signed, with 10 bits each for x, y and z.
uint32_t InTens(const float* normal) {
  const auto ten = [](float v) {
    return static_cast<uint32_t>(static_cast<int32_t>(
               std::floor(std::clamp(v, -1.0f, 1.0f) * 511.0f + 0.5f))) &
           0x3FFU;
  };
  return ten(normal[0]) | ten(normal[1]) << 10U | ten(normal[2]) << 20U;
}

// A buffer for one of the attributes of a mesh that's on the GPU already.
template <typename T>
void AddBuffer(Mesh* mesh, int location, const std::vector<T>& values, int size,
               int type, bool normalized) {
  rlEnableVertexArray(mesh->vaoId);
  mesh->vboId[location] = rlLoadVertexBuffer(
      values.data(), static_cast<int>(values.size() * sizeof(T)), false);
  rlSetVertexAttribute(location, size, type, normalized, 0, 0);
  rlEnableVertexAttribute(location);
  rlDisableVertexArray();
}

}  // namespace

Vector3 RoundedNormal(const float* packed, Vector3 flat) {
  constexpr float kLeast = 4096.5f;
  const float code = std::abs(packed[0]);
  return code < kLeast ? flat : UnpackNormal(code);
}

void PackRounded(Vector3 normal, Color color, bool sheen, float* packed) {
  packed[0] = PackNormal(normal) * (sheen ? -1.0f : 1.0f);
  packed[1] = PackColor(color);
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
  const Joints joints(mesh->vertices, count);
  std::vector<float> angles(count);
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
  const auto round = [&](std::span<const int> joint) {
    for (const int corner : joint) {
      angles[corner] = AngleAt(mesh->vertices, corner);
    }
    for (const int corner : joint) {
      const Vector3 own = normal(corner);
      const Color paint = color(corner);
      Vector3 sum{0.0f, 0.0f, 0.0f};
      Vector3 mixed{0.0f, 0.0f, 0.0f};
      float weight = 0.0f;
      for (const int other : joint) {
        if (Vector3DotProduct(own, normal(other)) < alike) {
          continue;
        }
        sum = Vector3Add(sum, Vector3Scale(normal(other), angles[other]));
        const Color c = color(other);
        if (c.a == paint.a && std::abs(c.r - paint.r) +
                                      std::abs(c.g - paint.g) +
                                      std::abs(c.b - paint.b) <=
                                  kOnePaint) {
          mixed = Vector3Add(mixed, Vector3Scale({static_cast<float>(c.r),
                                                  static_cast<float>(c.g),
                                                  static_cast<float>(c.b)},
                                                 angles[other]));
          weight += angles[other];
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
  };
  constexpr int kEach = 4096;
  Spread((joints.size() + kEach - 1) / kEach, [&](int part) {
    const int end = std::min(joints.size(), (part + 1) * kEach);
    for (int k = part * kEach; k < end; ++k) {
      round(joints[k]);
    }
  });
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
  faces_.Add({.corners = {a, b, c}, .colors = {color, color, color}});
}

void Triangles::Add(Vector3 a, Vector3 b, Vector3 c, Color color,
                    const Ball& ball) {
  balls_.Add({3 * size(), ball});
  Add(a, b, c, color);
}

void Triangles::Add(const std::array<Vector3, 3>& corners,
                    const std::array<Vector3, 3>& normals,
                    const std::array<Color, 3>& colors) {
  normals_.Add({3 * size(), normals});
  faces_.Add({.corners = corners, .colors = colors});
}

std::array<Vector3, 3> Triangles::Corners(int triangle) const {
  return faces_[triangle].corners;
}

Color Triangles::ColorOf(int triangle) const {
  return faces_[triangle].colors[0];
}

void Triangles::Bury(int triangle, const std::array<Ground, 3>& grounds) {
  grounds_.Add({3 * triangle, grounds});
}

void Triangles::Cover(const std::array<Color, 3>& turf) {
  covers_.Add({3 * (size() - 1), turf});
}

void Triangles::Grain(const std::array<Vector2, 3>& grain) {
  grains_.Add({3 * (size() - 1), grain});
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

void Triangles::Prepare() { extras_.resize(12 * faces_.size()); }

void Triangles::Light(int corner, float lamp, float shut) {
  extras_[4 * static_cast<std::size_t>(corner)] = lamp;
  extras_[4 * static_cast<std::size_t>(corner) + 1] = shut;
}

void Triangles::Sway(int corner, Vector2 most) {
  extras_[4 * static_cast<std::size_t>(corner) + 2] = most.x;
  extras_[4 * static_cast<std::size_t>(corner) + 3] = most.y;
}

Mesh Triangles::Copied() const {
  Mesh mesh{};
  mesh.triangleCount = size();
  mesh.vertexCount = 3 * size();
  const auto room = [&](std::size_t bytes) {
    return MemAlloc(static_cast<unsigned int>(mesh.vertexCount * bytes));
  };
  mesh.vertices = static_cast<float*>(room(sizeof(Vector3)));
  mesh.normals = static_cast<float*>(room(sizeof(Vector3)));
  mesh.colors = static_cast<unsigned char*>(room(sizeof(Color)));
  auto* places = reinterpret_cast<Vector3*>(mesh.vertices);
  auto* normals = reinterpret_cast<Vector3*>(mesh.normals);
  auto* colors = reinterpret_cast<Color*>(mesh.colors);
  int corner = 0;
  faces_.Each([&](const Facet& face) {
    const auto& [a, b, c] = face.corners;
    std::ranges::copy(face.corners, places + corner);
    std::ranges::copy(face.colors, colors + corner);
    std::fill_n(normals + corner, 3, FaceNormal(a, b, c));
    corner += 3;
  });
  normals_.Each([&](const auto& given) {
    std::ranges::copy(given.second, normals + given.first);
  });
  if (!extras_.empty()) {
    std::vector<float> extras = extras_;
    extras.resize(12 * faces_.size());
    mesh.tangents = MeshArray(extras);
  }
  RoundNormals(&mesh);
  if (mesh.texcoords2 == nullptr) {
    return mesh;
  }
  balls_.Each([&](const auto& round) {
    const auto& [first, ball] = round;
    for (int i = first; i < first + 3; ++i) {
      const float* at = mesh.vertices + 3 * i;
      const Vector3 out =
          Vector3Normalize(Vector3Subtract({at[0], at[1], at[2]}, ball.middle));
      PackRounded(out, ball.color, false, mesh.texcoords2 + 2 * i);
    }
  });
  covers_.Each([&](const auto& cover) {
    const auto& [first, turf] = cover;
    for (std::size_t k = 0; k < 3; ++k) {
      mesh.texcoords2[2 * (first + k) + 1] = PackColor(turf[k]);
    }
  });
  grounds_.Each([&](const auto& buried) {
    const auto& [first, grounds] = buried;
    for (int k = 0; k < 3; ++k) {
      const Ground& ground = grounds.at(k);
      float* packed = mesh.texcoords2 + 2 * (first + k);
      const float share =
          std::clamp((kFree - ground.over) / (kFree - kBuried), 0.0f, 1.0f);
      PackGrounded(Vector3Normalize(Vector3Lerp(
                       UnpackNormal(std::abs(packed[0])), ground.up, share)),
                   ground.color, ground.over, packed);
    }
  });
  return mesh;
}

void Triangles::AddGrain(Mesh* mesh) const {
  if (grains_.size() == 0) {
    return;
  }
  std::vector<float> placed(
      2 * (static_cast<std::size_t>(grains_[grains_.size() - 1].first) + 3));
  grains_.Each([&placed](const auto& given) {
    const auto& [first, grain] = given;
    for (std::size_t k = 0; k < 3; ++k) {
      placed[2 * (first + k)] = grain[k].x;
      placed[2 * (first + k) + 1] = grain[k].y;
    }
  });
  // Not by UploadMesh(), which reads one for each vertex.
  AddBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, placed, 2,
            RL_FLOAT, false);
  mesh->texcoords = MeshArray(placed);
}

Mesh Triangles::Upload() const {
  Mesh mesh = Copied();
  UploadMesh(&mesh, false);
  AddGrain(&mesh);
  return mesh;
}

Mesh Triangles::UploadStill() const {
  constexpr int kHalfFloat = 0x140B;
  constexpr int kTens = 0x8D9F;
  Mesh mesh = Copied();
  const std::size_t corners = mesh.vertexCount;
  float* normals = std::exchange(mesh.normals, nullptr);
  float* extras = std::exchange(mesh.tangents, nullptr);
  UploadMesh(&mesh, false);
  std::vector<uint32_t> tens(corners);
  for (std::size_t i = 0; i < corners; ++i) {
    tens[i] = InTens(normals + 3 * i);
  }
  AddBuffer(&mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, tens, 4, kTens,
            true);
  if (extras != nullptr) {
    std::vector<uint16_t> halves(4 * corners);
    std::transform(extras, extras + halves.size(), halves.begin(),
                   meshopt_quantizeHalf);
    AddBuffer(&mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, halves, 4,
              kHalfFloat, false);
  }
  AddGrain(&mesh);
  MemFree(normals);
  MemFree(extras);
  MemFree(std::exchange(mesh.texcoords, nullptr));
  MemFree(std::exchange(mesh.texcoords2, nullptr));
  return mesh;
}

Mesh UploadFaces(const std::vector<Face>& faces) {
  Triangles triangles;
  for (const Face& face : faces) {
    triangles.Add(face.a, face.b, face.c, face.color);
  }
  return triangles.Upload();
}

}  // namespace nanommo
