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
  // std::rint() is one instruction in WebAssembly, and std::round() a call.
  const auto part = [](float v) {
    return static_cast<uint64_t>(static_cast<int>(std::rint(v / kWeld)) +
                                 (1 << 20)) &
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

// std::acos() within 0.0001, which takes a call in WebAssembly. From the
// Handbook of Mathematical Functions by Abramowitz and Stegun, 4.4.45.
float AngleOf(float cosine) {
  const float x = std::min(std::abs(cosine), 1.0f);
  const float angle =
      std::sqrt(1.0f - x) *
      (1.5707288f + x * (-0.2121144f + x * (0.0742610f - 0.0187293f * x)));
  return cosine < 0.0f ? PI - angle : angle;
}

// Angle at a vertex in radians, the weight of the normal of the face.
float AngleAt(const float* vertices, int corner) {
  const int first = corner - corner % 3;
  const auto at = [&](int i) {
    const float* v = vertices + 3 * (first + (corner % 3 + i) % 3);
    return Vector3{v[0], v[1], v[2]};
  };
  const Vector3 one = Vector3Subtract(at(1), at(0));
  const Vector3 other = Vector3Subtract(at(2), at(0));
  const float lengths =
      std::sqrt(Vector3LengthSqr(one) * Vector3LengthSqr(other));
  return lengths > 0.0f ? AngleOf(Vector3DotProduct(one, other) / lengths)
                        : 0.0f;
}

// Maximum sum of channel differences, of 765, for blending two colors.
constexpr int kOnePaint = 96;

bool Blend(Color a, Color b) {
  return a.a == b.a &&
         std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) <=
             kOnePaint;
}

// Square of the distance between the normals of two faces in one plane. Less
// than a step of PackNormal().
constexpr float kOnePlane = 1e-7f;

// In meters over the ground, up to where a corner has the ground's normal, and
// from where on it keeps the normal of the mesh.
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
    return 1.0f + std::rint((0.5f * v + 0.5f) * 4094.0f);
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

// Mixes the normals and the colors of the faces round a corner, up to a crease.
class Smoothing {
 public:
  explicit Smoothing(const Mesh& mesh)
      : mesh_(mesh),
        normals_(reinterpret_cast<const Vector3*>(mesh.normals)),
        colors_(reinterpret_cast<const Color*>(mesh.colors)) {}

  // The corners of a joint, into the second texture coordinates of the mesh.
  void Pack(std::span<const int> joint) {
    angles_.clear();
    for (const int corner : joint) {
      if (Plain(joint, corner)) {
        Put(corner, normals_[corner], ColorAt(corner));
        continue;
      }
      if (angles_.empty()) {
        for (const int other : joint) {
          angles_.push_back(AngleAt(mesh_.vertices, other));
        }
      }
      Mix(joint, corner);
    }
  }

 private:
  Color ColorAt(int corner) const {
    return colors_ != nullptr ? colors_[corner] : WHITE;
  }

  bool Smooth(int corner, int other) const {
    return Vector3DotProduct(normals_[corner], normals_[other]) >= alike_;
  }

  // Whether the faces before a crease are in the plane of the corner's and have
  // the same color, as on a wall or a plank. Their mix is what the corner has.
  bool Plain(std::span<const int> joint, int corner) const {
    const Color paint = ColorAt(corner);
    return std::ranges::all_of(joint, [&](int other) {
      if (Vector3DistanceSqr(normals_[corner], normals_[other]) > kOnePlane) {
        return !Smooth(corner, other);
      }
      const Color color = ColorAt(other);
      return ColorIsEqual(color, paint) || !Blend(color, paint);
    });
  }

  void Mix(std::span<const int> joint, int corner) const {
    const Color paint = ColorAt(corner);
    Vector3 sum{};
    Vector3 mixed{};
    float weight = 0.0f;
    for (std::size_t k = 0; k < joint.size(); ++k) {
      const int other = joint[k];
      if (!Smooth(corner, other)) {
        continue;
      }
      sum = Vector3Add(sum, Vector3Scale(normals_[other], angles_[k]));
      const Color c = ColorAt(other);
      if (Blend(c, paint)) {
        mixed = Vector3Add(mixed, Vector3Scale({static_cast<float>(c.r),
                                                static_cast<float>(c.g),
                                                static_cast<float>(c.b)},
                                               angles_[k]));
        weight += angles_[k];
      }
    }
    const auto channel = [weight](float total) {
      return static_cast<unsigned char>(std::rint(total / weight));
    };
    Put(corner,
        Vector3LengthSqr(sum) > 1e-12f ? Vector3Normalize(sum)
                                       : normals_[corner],
        weight > 0.0f ? Color{channel(mixed.x), channel(mixed.y),
                              channel(mixed.z), paint.a}
                      : paint);
  }

  void Put(int corner, Vector3 normal, Color color) const {
    PackRounded(normal, color, false,
                mesh_.texcoords2 + 2 * static_cast<std::size_t>(corner));
  }

  const Mesh& mesh_;
  const float alike_ = std::cos(kCrease * DEG2RAD);
  const Vector3* normals_;
  const Color* colors_;
  // Of the joint, by corner. Empty until one of them needs a mix.
  std::vector<float> angles_;
};

// Signed, with 10 bits each for x, y and z, and a w of 1 in the last two.
uint32_t InTens(const float* normal) {
  const auto ten = [](float v) {
    return static_cast<uint32_t>(static_cast<int32_t>(
               std::floor(std::clamp(v, -1.0f, 1.0f) * 511.0f + 0.5f))) &
           0x3FFU;
  };
  return ten(normal[0]) | ten(normal[1]) << 10U | ten(normal[2]) << 20U |
         1U << 30U;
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
  mesh->texcoords2 = static_cast<float*>(
      MemAlloc(static_cast<unsigned int>(2 * count * sizeof(float))));
  constexpr int kEach = 4096;
  Spread((joints.size() + kEach - 1) / kEach, [&](int part) {
    Smoothing smoothing(*mesh);
    const int end = std::min(joints.size(), (part + 1) * kEach);
    for (int k = part * kEach; k < end; ++k) {
      smoothing.Pack(joints[k]);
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

void Triangles::Paint(int triangle, const std::array<Color, 3>& colors) {
  faces_[triangle].colors = colors;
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

void Triangles::Hem(const std::array<bool, 3>& corners) {
  for (int k = 0; k < 3; ++k) {
    if (corners.at(k)) {
      hems_.Add(3 * (size() - 1) + k);
    }
  }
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
  hems_.Each([&tens](int corner) { tens[corner] &= 0x3FFFFFFFU; });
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
