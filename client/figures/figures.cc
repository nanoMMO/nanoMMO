#include "client/figures/figures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/base/no_destructor.h"

#include "client/figures/hair.h"
#include "client/figures/plumes.h"
#include "client/figures/sheets.h"
#include "client/figures/shells.h"
#include "client/figures/skin.h"
#include "client/figures/skull.h"
#include "client/figures/solids.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// A cap is a pole and a ring this far round from it.
constexpr int kSides = 8;
constexpr float kCapAngle = 55.0f * DEG2RAD;

template <typename T>
T* Copy(const std::vector<T>& values) {
  // UnloadMesh frees it, which calls for raylib's allocator.
  T* copy = static_cast<T*>(MemAlloc(values.size() * sizeof(T)));
  std::ranges::copy(values, copy);
  return copy;
}

class Builder {
 public:
  Builder() = default;
  explicit Builder(const HeadShape& head) : head_(head) {}

  // By the shape's normals, as the corners can come in either order.
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc,
           Color color, int bone) {
    for (const auto& [at, normal] :
         {std::pair{&a, &na}, std::pair{&b, &nb}, std::pair{&c, &nc}}) {
      *normal = head_.NormalAt(*at, *normal);
      *at = head_.At(*at);
    }
    Vector3 face = FaceNormal(a, b, c);
    if (Vector3DotProduct(face, Vector3Add(Vector3Add(na, nb), nc)) < 0.0f) {
      std::swap(b, c);
      std::swap(nb, nc);
      face = Vector3Negate(face);
    }
    for (const auto& [corner, round] :
         {std::pair{a, na}, std::pair{b, nb}, std::pair{c, nc}}) {
      positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
      normals_.insert(normals_.end(), {face.x, face.y, face.z});
      colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
      bones_.insert(bones_.end(), {static_cast<unsigned char>(bone), 0, 0, 0});
      weights_.insert(weights_.end(), {1.0f, 0.0f, 0.0f, 0.0f});
      Round(corner, round, color);
    }
  }

  void Add(const SkinCorner& corner) {
    const auto& [from, was, color, bones, weights] = corner;
    const Vector3 at = head_.At(from);
    const Vector3 normal = head_.NormalAt(from, was);
    positions_.insert(positions_.end(), {at.x, at.y, at.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
    bones_.insert(bones_.end(), bones.begin(), bones.end());
    weights_.insert(weights_.end(), weights.begin(), weights.end());
    Round(at, normal, color);
  }

  // Flat, with the corners' normals for the styles.
  void Add(std::span<const SkinCorner, 3> corners) {
    const std::size_t first = normals_.size();
    for (const SkinCorner& corner : corners) {
      Add(corner);
    }
    const Vector3 face =
        FaceNormal(head_.At(corners[0].at), head_.At(corners[1].at),
                   head_.At(corners[2].at));
    for (std::size_t i = first; i < normals_.size(); i += 3) {
      normals_[i] = face.x;
      normals_[i + 1] = face.y;
      normals_[i + 2] = face.z;
    }
  }

  // From here on a corner's rounded normal leans this far, from 0 to 1, to the
  // way out of a ball about `middle`, and it's one color among its neighbors
  // and takes a band of light, as hair does.
  void Bend(Vector3 middle, float share, Color mass) {
    middle_ = middle;
    bent_ = share;
    mass_ = mass;
  }

  void Rebase(Vector3 origin, float scale) {
    for (std::size_t i = 0; i < positions_.size(); i += 3) {
      positions_[i] = (positions_[i] - origin.x) * scale;
      positions_[i + 1] = (positions_[i + 1] - origin.y) * scale;
      positions_[i + 2] = (positions_[i + 2] - origin.z) * scale;
    }
  }

  Mesh Upload(bool boned = true) const {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(positions_.size() / 3);
    mesh.triangleCount = mesh.vertexCount / 3;
    mesh.vertices = Copy(positions_);
    mesh.normals = Copy(normals_);
    mesh.colors = Copy(colors_);
    if (boned) {
      mesh.boneIndices = Copy(bones_);
      mesh.boneWeights = Copy(weights_);
    }
    mesh.texcoords2 = Copy(rounded_);
    UploadMesh(&mesh, false);
    return mesh;
  }

 private:
  // The shape's own normal there, which lights its faces as one round shape
  // under the looks of style.h.
  void Round(Vector3 at, Vector3 normal, Color color) {
    const Vector3 out = Vector3Normalize(Vector3Subtract(at, middle_));
    const Vector3 round =
        bent_ > 0.0f ? Vector3Normalize(Vector3Lerp(normal, out, bent_))
                     : normal;
    rounded_.resize(rounded_.size() + 2);
    PackRounded(round, bent_ > 0.0f ? mass_ : color, bent_ > 0.0f,
                &rounded_[rounded_.size() - 2]);
  }

  HeadShape head_;
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  std::vector<unsigned char> bones_;
  std::vector<float> weights_;
  std::vector<float> rounded_;
  Vector3 middle_{};
  float bent_ = 0.0f;
  Color mass_ = WHITE;
};

// The lean goes from none at a pole to a quarter turn round the side.
struct Ring {
  Vector3 middle;
  float radius;
  float lean;
};

void AddLimb(Builder& out, Vector3 a, Vector3 b, float ra, float rb,
             float flatten, Color color, int bone) {
  const Vector3 axis = Vector3Normalize(Vector3Subtract(b, a));
  // clang-tidy's analyzer loses a structured binding in the lambda.
  const std::pair<Vector3, Vector3> across = Across(axis);
  const Vector3 u = across.first;
  const Vector3 v = across.second;
  const float c = std::cos(kCapAngle);
  const float s = std::sin(kCapAngle);
  const std::array<Ring, 6> rings = {{
      {Vector3Subtract(a, Vector3Scale(axis, ra)), 0.0f, 0.0f},
      {Vector3Subtract(a, Vector3Scale(axis, ra * c)), ra * s, kCapAngle},
      {a, ra, kPi / 2.0f},
      {b, rb, kPi / 2.0f},
      {Vector3Add(b, Vector3Scale(axis, rb * c)), rb * s, kPi - kCapAngle},
      {Vector3Add(b, Vector3Scale(axis, rb)), 0.0f, kPi},
  }};
  auto corner = [&](const Ring& ring, int i) {
    const float turn = 2.0f * kPi * (i + 0.5f) / kSides;
    const Vector3 out_u = Vector3Scale(u, std::cos(turn));
    const Vector3 out_v = Vector3Scale(v, std::sin(turn));
    const Vector3 at = Vector3Add(
        ring.middle, Vector3Add(Vector3Scale(out_u, ring.radius),
                                Vector3Scale(out_v, ring.radius * flatten)));
    const Vector3 around = Vector3Normalize(
        Vector3Add(out_u, Vector3Scale(out_v, 1.0f / flatten)));
    const Vector3 normal = Vector3Add(Vector3Scale(around, std::sin(ring.lean)),
                                      Vector3Scale(axis, -std::cos(ring.lean)));
    return std::pair{at, normal};
  };
  for (std::size_t r = 0; r + 1 < rings.size(); ++r) {
    for (int i = 0; i < kSides; ++i) {
      const auto [a0, n0] = corner(rings[r], i);
      const auto [a1, n1] = corner(rings[r], (i + 1) % kSides);
      const auto [b0, m0] = corner(rings[r + 1], i);
      const auto [b1, m1] = corner(rings[r + 1], (i + 1) % kSides);
      if (r == 0) {
        out.Add(a0, b1, b0, n0, m1, m0, color, bone);
      } else if (r + 2 == rings.size()) {
        out.Add(a0, a1, b0, n0, n1, m0, color, bone);
      } else {
        out.Add(a0, a1, b1, n0, n1, m1, color, bone);
        out.Add(a0, b1, b0, n0, m1, m0, color, bone);
      }
    }
  }
}

// Each level of detail splits the faces of an icosahedron in four.
void AddBall(Builder& out, Vector3 middle, Vector3 radii, Color color, int bone,
             int detail) {
  const float t = (1.0f + std::sqrt(5.0f)) / 2.0f;
  std::array<Vector3, 12> corners = {{{-1, t, 0},
                                      {1, t, 0},
                                      {-1, -t, 0},
                                      {1, -t, 0},
                                      {0, -1, t},
                                      {0, 1, t},
                                      {0, -1, -t},
                                      {0, 1, -t},
                                      {t, 0, -1},
                                      {t, 0, 1},
                                      {-t, 0, -1},
                                      {-t, 0, 1}}};
  for (Vector3& corner : corners) {
    corner = Vector3Normalize(corner);
  }
  constexpr std::array<std::array<int, 3>, 20> kFaces = {
      {{0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
       {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
       {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
       {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1}}};
  auto place = [&](Vector3 p) {
    return Vector3Add(middle, {p.x * radii.x, p.y * radii.y, p.z * radii.z});
  };
  auto normal = [&](Vector3 p) {
    return Vector3Normalize({p.x / radii.x, p.y / radii.y, p.z / radii.z});
  };
  auto add = [&](Vector3 a, Vector3 b, Vector3 c) {
    out.Add(place(a), place(b), place(c), normal(a), normal(b), normal(c),
            color, bone);
  };
  std::vector<std::array<Vector3, 3>> faces;
  faces.reserve(kFaces.size());
  for (const auto& [i, j, k] : kFaces) {
    faces.push_back({corners[i], corners[j], corners[k]});
  }
  for (int level = 0; level < detail; ++level) {
    std::vector<std::array<Vector3, 3>> finer;
    for (const auto& [a, b, c] : faces) {
      const Vector3 ab = Vector3Normalize(Vector3Add(a, b));
      const Vector3 bc = Vector3Normalize(Vector3Add(b, c));
      const Vector3 ca = Vector3Normalize(Vector3Add(c, a));
      finer.insert(finer.end(),
                   {{a, ab, ca}, {b, bc, ab}, {c, ca, bc}, {ab, bc, ca}});
    }
    faces = std::move(finer);
  }
  for (const auto& [a, b, c] : faces) {
    add(a, b, c);
  }
}

constexpr float kThin = 0.6f;

Builder Shaped(const Model& model, const std::vector<figures::Part>& parts,
               float metre, float blend, const HeadShape& head) {
  Builder out(head);
  std::vector<Solid> solids = SolidsOf(model, parts, metre);
  const auto details = std::stable_partition(
      solids.begin(), solids.end(), [blend](const Solid& solid) {
        return blend > 0.0f && Thickness(solid) > kThin * blend;
      });
  const std::vector<Solid> flesh(solids.begin(), details);
  for (const SkinCorner& corner : Skin(flesh, blend)) {
    out.Add(corner);
  }
  for (const Solid& solid : std::span(details, solids.end())) {
    if (solid.ball) {
      const Vector3 at = Density(flesh, solid.start, blend) > 1.0f
                             ? OntoSkin(flesh, solid.start, blend)
                             : solid.start;
      AddBall(out, at, solid.size, solid.color, solid.bone,
              head.Shapes(at) ? 2 : 1);
    } else {
      AddLimb(out, solid.start, solid.end, solid.size.x, solid.size.y,
              solid.flatten, solid.color, solid.bone);
    }
  }
  for (const figures::Part& part : parts) {
    std::vector<SkinCorner> corners;
    if (part.shape() == figures::Part::SHAPE_SHELL) {
      corners = Shell(model, part, metre);
    } else if (part.shape() == figures::Part::SHAPE_SHEET) {
      corners = Folded(model, part, metre);
    } else if (part.shape() == figures::Part::SHAPE_PLUMES) {
      corners = Feathered(model, part, metre);
    } else if (part.shape() == figures::Part::SHAPE_SKULL) {
      corners = Skull(model, part, metre);
    }
    for (std::size_t i = 0; i < corners.size(); i += 3) {
      out.Add(std::span(corners).subspan(i).first<3>());
    }
  }
  return out;
}

Mesh Build(const Model& model, const std::vector<figures::Part>& parts,
           float metre, float blend, const HeadShape& head) {
  return Shaped(model, parts, metre, blend, head).Upload();
}

}  // namespace

Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre, const HeadShape& shape,
              float most) {
  const int head = BoneNamed(model, "Head");
  const auto [middle, radius] = HeadBallOf(model, body, metre);
  if (radius <= 0.0f) {
    return {};
  }
  std::vector<Solid> solids = SolidsOf(model, body, metre);
  std::erase_if(solids, [&](const Solid& s) { return s.bone == head; });
  auto inside = [&](Vector3 p) {
    const Vector3 at = Vector3Add(middle, Vector3Scale(p, radius));
    float d = 1e9f;
    for (const Solid& solid : solids) {
      d = std::min(d, Distance(solid, at));
    }
    return d / radius;
  };
  // Grown once a style, as the builds differ too little below the head.
  static absl::NoDestructor<std::map<std::string, Grown>> grown_before;
  const std::string key = style.SerializeAsString();
  auto found = grown_before->find(key);
  if (found == grown_before->end()) {
    found = grown_before->emplace(key, Grow(style, inside)).first;
  }
  const Grown& grown = found->second;
  Builder out(shape);
  float shades = 0.0f;
  for (const float shade : grown.shades) {
    shades += shade;
  }
  const auto mean = static_cast<unsigned char>(std::lround(
      255.0f * shades / std::max<float>(grown.shades.size(), 1.0f)));
  out.Bend(middle, 0.55f, {mean, mean, mean, 255});
  for (size_t i = 0; i < grown.triangles.size(); ++i) {
    const auto& [a, b, c] = grown.triangles[i];
    auto place = [&](int corner) {
      Vector3 at = grown.points[corner];
      const float off = Vector3Length(at) - 1.0f;
      if (most > 0.0f && off > 0.0f) {
        // Keeps the order of the layers.
        const float pressed = most * (1.0f - std::exp(-off / most));
        at = Vector3Scale(at, (1.0f + pressed) / (1.0f + off));
      }
      return Vector3Add(middle, Vector3Scale(at, radius));
    };
    const auto shade =
        static_cast<unsigned char>(std::lround(grown.shades[i] * 255.0f));
    out.Add(place(a), place(b), place(c), grown.normals[a], grown.normals[b],
            grown.normals[c], {shade, shade, shade, 255}, head);
  }
  return out.Upload();
}

void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend, const HeadShape& head) {
  const Mesh mesh = Build(model, parts, metre, blend, head);
  for (int i = 0; i < model.meshCount; ++i) {
    UnloadMesh(model.meshes[i]);
  }
  MemFree(model.meshes);
  MemFree(model.meshMaterial);
  model.meshCount = 1;
  model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh)));
  model.meshes[0] = mesh;
  model.meshMaterial = static_cast<int*>(MemAlloc(sizeof(int)));
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
}

Mesh Parts(const Model& model, const std::vector<figures::Part>& parts,
           float metre, const HeadShape& head) {
  return Build(model, parts, metre, 0.0f, head);
}

Mesh Loosened(const Model& model, const std::vector<figures::Part>& parts,
              float metre, int bone, float scale) {
  Builder out = Shaped(model, parts, metre, 0.0f, {});
  out.Rebase(model.skeleton.bindPose[bone].translation, scale);
  return out.Upload(false);
}

}  // namespace nanommo
