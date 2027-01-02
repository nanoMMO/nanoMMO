#include "client/figures/figures.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>
#include "absl/base/no_destructor.h"

#include "client/figures/corner_marks.h"
#include "client/figures/face.h"
#include "client/figures/fingers.h"
#include "client/figures/hair.h"
#include "client/figures/plumes.h"
#include "client/figures/sheets.h"
#include "client/figures/shells.h"
#include "client/figures/skin.h"
#include "client/figures/skull.h"
#include "client/figures/solids.h"
#include "client/render/corner_cache.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// A cap is a pole and a ring this far round from it.
constexpr int kSides = 8;
constexpr float kCapAngle = 55.0f * DEG2RAD;

// The color of hair among the neighbors as a share of the full one, which
// leaves room for locks that are lighter.
constexpr float kHairMean = 0.82f;

// Alpha at the far edge of a lock, below those that mark materials in
// world.frag.
constexpr float kHairAcross = 180.0f;

class Builder {
 public:
  Builder() = default;
  explicit Builder(const HeadShape& head) : head_(head) {}

  // By the shape's normals, as the corners can come in either order.
  void Add(Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc,
           Color color, int bone, figures::Surface surface = figures::BARE) {
    // A corner on a crease takes the normal of the side.
    constexpr float kAside = 0.1f;
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
    for (const auto& [at, normal] :
         {std::pair{&a, &na}, std::pair{&b, &nb}, std::pair{&c, &nc}}) {
      if (head_.Creases(*at)) {
        *normal = head_.NormalAt(Vector3Lerp(*at, middle, kAside), *normal);
        *at = head_.At(*at);
      } else {
        std::tie(*at, *normal) = OnHead(*at, *normal);
      }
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
      surfaces_.push_back(surface);
      Round(corner, round, color);
    }
  }

  void Add(const SkinCorner& corner) {
    const auto& [from, was, color, bones, weights, surface] = corner;
    const auto [at, normal] = OnHead(from, was);
    positions_.insert(positions_.end(), {at.x, at.y, at.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
    bones_.insert(bones_.end(), bones.begin(), bones.end());
    weights_.insert(weights_.end(), weights.begin(), weights.end());
    surfaces_.push_back(surface);
    Round(at, normal, color);
  }

  // Flat, with the corners' normals for the styles.
  void Add(std::span<const SkinCorner, 3> corners) {
    const std::size_t first = normals_.size();
    for (const SkinCorner& corner : corners) {
      Add(corner);
    }
    const auto added = [&](std::size_t corner) {
      const float* at = &positions_[first + 3 * corner];
      return Vector3{at[0], at[1], at[2]};
    };
    const Vector3 face = FaceNormal(added(0), added(1), added(2));
    for (std::size_t i = first; i < normals_.size(); i += 3) {
      normals_[i] = face.x;
      normals_[i + 1] = face.y;
      normals_[i + 2] = face.z;
    }
  }

  // From here on a corner's rounded normal leans this far, from 0 to 1, to the
  // way out of a ball about `middle`, and it's one color among the neighbors
  // and takes a band of light, as hair does.
  void Bend(Vector3 middle, float share, Color mass) {
    middle_ = middle;
    bent_ = share;
    mass_ = mass;
  }

  bool empty() const { return positions_.empty(); }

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
    mesh.vertices = MeshArray(positions_);
    mesh.normals = MeshArray(normals_);
    mesh.colors = MeshArray(colors_);
    if (boned) {
      mesh.boneIndices = MeshArray(bones_);
      mesh.boneWeights = MeshArray(weights_);
    }
    mesh.texcoords2 = MeshArray(rounded_);
    if (std::ranges::any_of(surfaces_, [](figures::Surface surface) {
          return surface != figures::BARE;
        })) {
      mesh.tangents = Marked();
    }
    UploadMesh(&mesh, false);
    return mesh;
  }

 private:
  float* Marked() const {
    std::vector<Vector4> marks;
    marks.reserve(surfaces_.size());
    for (const figures::Surface surface : surfaces_) {
      marks.push_back(
          CornerMark(static_cast<int>(marks.size() % 3), MarkOf(surface)));
    }
    return reinterpret_cast<float*>(MeshArray(marks));
  }

  // The place and the normal through the outline of the head.
  std::pair<Vector3, Vector3> OnHead(Vector3 at, Vector3 normal) {
    return on_head_.Of(at, normal, [&] {
      return std::pair{head_.At(at), head_.NormalAt(at, normal)};
    });
  }

  // The shape's normal there, which lights the faces as one round shape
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
  CornerCache<std::pair<Vector3, Vector3>> on_head_;
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  std::vector<unsigned char> bones_;
  std::vector<float> weights_;
  std::vector<float> rounded_;
  std::vector<figures::Surface> surfaces_;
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

void AddLimb(Builder& out, const Solid& solid) {
  const Vector3 a = solid.start;
  const Vector3 b = solid.end;
  const float ra = solid.size.x;
  const float rb = solid.size.y;
  const auto add = [&](Vector3 p, Vector3 q, Vector3 r, Vector3 np, Vector3 nq,
                       Vector3 nr) {
    out.Add(p, q, r, np, nq, nr, solid.color, solid.bone, solid.surface);
  };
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
        ring.middle,
        Vector3Add(Vector3Scale(out_u, ring.radius),
                   Vector3Scale(out_v, ring.radius * solid.flatten)));
    const Vector3 around = Vector3Normalize(
        Vector3Add(out_u, Vector3Scale(out_v, 1.0f / solid.flatten)));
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
        add(a0, b1, b0, n0, m1, m0);
      } else if (r + 2 == rings.size()) {
        add(a0, a1, b0, n0, n1, m0);
      } else {
        add(a0, a1, b1, n0, n1, m1);
        add(a0, b1, b0, n0, m1, m0);
      }
    }
  }
}

using Triangle = std::array<Vector3, 3>;

// Cuts the triangles of a unit ball in two where `axis` is 0. Neighbors get the
// same corners on a shared edge.
std::vector<Triangle> Cut(const std::vector<Triangle>& faces,
                          float Vector3::*axis) {
  constexpr float kOn = 1e-4f;
  std::vector<Triangle> halves;
  halves.reserve(faces.size());
  for (const Triangle& face : faces) {
    std::array<std::vector<Vector3>, 2> sides;
    for (std::size_t i = 0; i < face.size(); ++i) {
      const Vector3 a = face[i];
      const Vector3 b = face[(i + 1) % face.size()];
      const float from = a.*axis;
      const float to = b.*axis;
      if (from > -kOn) {
        sides[0].push_back(a);
      }
      if (from < kOn) {
        sides[1].push_back(a);
      }
      if ((from > kOn && to < -kOn) || (from < -kOn && to > kOn)) {
        Vector3 on = Vector3Lerp(a, b, from / (from - to));
        on.*axis = 0.0f;
        on = Vector3Normalize(on);
        sides[0].push_back(on);
        sides[1].push_back(on);
      }
    }
    for (const std::vector<Vector3>& side : sides) {
      const bool flat = std::ranges::all_of(
          side, [&](const Vector3& p) { return std::fabs(p.*axis) <= kOn; });
      for (std::size_t i = 2; i < side.size() && !flat; ++i) {
        halves.push_back({side[0], side[i - 1], side[i]});
      }
    }
  }
  return halves;
}

// Each level of detail splits the faces of an icosahedron in four. `half` is
// multiplied into the front of the left half.
void AddBall(Builder& out, const Solid& solid, Vector3 middle, int detail,
             std::optional<Color> half = std::nullopt) {
  const Vector3 radii = solid.size;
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
    const bool halved =
        half && a.x + b.x + c.x > 0.0f && a.z + b.z + c.z > 0.0f;
    out.Add(place(a), place(b), place(c), normal(a), normal(b), normal(c),
            halved ? ColorTint(solid.color, *half) : solid.color, solid.bone,
            solid.surface);
  };
  std::vector<Triangle> faces;
  faces.reserve(kFaces.size());
  for (const auto& [i, j, k] : kFaces) {
    faces.push_back({corners[i], corners[j], corners[k]});
  }
  for (int level = 0; level < detail; ++level) {
    std::vector<Triangle> finer;
    for (const auto& [a, b, c] : faces) {
      const Vector3 ab = Vector3Normalize(Vector3Add(a, b));
      const Vector3 bc = Vector3Normalize(Vector3Add(b, c));
      const Vector3 ca = Vector3Normalize(Vector3Add(c, a));
      finer.insert(finer.end(),
                   {{a, ab, ca}, {b, bc, ab}, {c, ca, bc}, {ab, bc, ca}});
    }
    faces = std::move(finer);
  }
  if (half) {
    faces = Cut(Cut(faces, &Vector3::x), &Vector3::z);
  }
  for (const auto& [a, b, c] : faces) {
    add(a, b, c);
  }
}

constexpr float kThin = 0.6f;

// `half` is for the left half of the face.
Builder Shaped(const Model& model, const std::vector<figures::Part>& given,
               float metre, float blend, const HeadShape& head,
               std::optional<Color> half = std::nullopt) {
  Builder out(head);
  const std::vector<figures::Part> parts = OntoFingers(model, given, metre);
  std::vector<Solid> solids = SolidsOf(model, parts, metre);
  const auto details = std::stable_partition(
      solids.begin(), solids.end(), [blend](const Solid& solid) {
        return blend > 0.0f && Thickness(solid) > kThin * blend;
      });
  const Flesh flesh({solids.begin(), details}, blend);
  for (const SkinCorner& corner : flesh.Skin()) {
    out.Add(corner);
  }
  for (const Solid& solid : std::span(details, solids.end())) {
    if (solid.ball) {
      const Vector3 at =
          flesh.Covers(solid.start) ? flesh.OntoSkin(solid.start) : solid.start;
      const bool face = head.Shapes(at);
      AddBall(out, solid, at, face ? 2 : 1, face ? half : std::nullopt);
    } else {
      AddLimb(out, solid);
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
           float metre, float blend, const HeadShape& head,
           std::optional<Color> half = std::nullopt) {
  return Shaped(model, parts, metre, blend, head, half).Upload();
}

}  // namespace

Mesh GrowHair(const Model& model, const std::vector<figures::Part>& body,
              const figures::Locks& style, float metre, const HeadShape& shape,
              float most, uint32_t way) {
  const int head = BoneNamed(model, "Head");
  const HeadBall ball = HeadBallOf(model, body, metre);
  const Vector3 middle = ball.middle;
  const float radius = ball.radius;
  if (radius <= 0.0f) {
    return {};
  }
  std::vector<SolidField> fields;
  for (const Solid& solid : SolidsOf(model, body, metre)) {
    if (solid.bone != head) {
      fields.emplace_back(solid);
    }
  }
  auto inside = [&](Vector3 p) {
    // Where the lock ends up, on a head of that size.
    const Vector3 at = shape.At(Vector3Add(middle, Vector3Scale(p, radius)));
    float d = 1e9f;
    for (const SolidField& field : fields) {
      d = std::min(d, field.At(at).distance);
    }
    return d / radius;
  };
  // Grown once a style, as the builds differ too little below the head.
  static absl::NoDestructor<std::map<std::string, Haircut>> grown_before;
  const std::string key = style.SerializeAsString();
  auto found = grown_before->find(key);
  if (found == grown_before->end()) {
    found = grown_before->emplace(key, Grow(style, inside)).first;
  }
  const Haircut& cut = found->second;
  Builder out(shape);
  constexpr auto kMean = static_cast<unsigned char>(255.0f * kHairMean);
  out.Bend(middle, 0.5f, {kMean, kMean, kMean, 255});
  for (std::size_t i = 0; i < cut.triangles.size(); ++i) {
    const float tone = ToneOf(cut.locks[i], way);
    std::array<SkinCorner, 3> corners;
    for (std::size_t k = 0; k < 3; ++k) {
      const Haircut::Corner& corner = cut.corners[cut.triangles[i][k]];
      Vector3 at = corner.at;
      const float off = Vector3Length(at) - 1.0f;
      if (most > 0.0f && off > 0.0f) {
        // Keeps the order of the layers.
        const float pressed = most * (1.0f - std::exp(-off / most));
        at = Vector3Scale(at, (1.0f + pressed) / (1.0f + off));
      }
      const auto shade = static_cast<unsigned char>(std::lround(
          255.0f * std::clamp(corner.shade * tone * kHairMean, 0.0f, 1.0f)));
      corners[k] = {.at = Vector3Add(middle, Vector3Scale(at, radius)),
                    .normal = corner.normal,
                    .color = {shade, shade, shade,
                              static_cast<unsigned char>(
                                  std::lround(kHairAcross * corner.across))},
                    .bones = {static_cast<unsigned char>(head), 0, 0, 0},
                    .weights = {1.0f, 0.0f, 0.0f, 0.0f}};
    }
    out.Add(corners);
  }
  return out.Upload();
}

Mesh DrawFace(const Model& model, const std::vector<figures::Part>& body,
              const figures::Figures& figures, const FacePick& pick,
              float metre, const HeadShape& head) {
  // Radii of the ball off the skin, more than the flat faces of the head are
  // inside of it.
  constexpr float kOff = 0.022f;
  constexpr float kLineOff = 0.028f;
  const int bone = BoneNamed(model, "Head");
  const HeadBall ball = HeadBallOf(model, body, metre);
  const Vector3 middle = ball.middle;
  const float radius = ball.radius;
  if (radius <= 0.0f) {
    return {};
  }
  Builder out(head);
  const auto add = [&](const FacePiece& piece, const figures::Point& from,
                       float side) {
    const float off = piece.line ? kLineOff : kOff;
    const auto normal = [&](Vector2 at) {
      const float x = from.x() + at.x;
      const float y = from.y() + at.y;
      return Vector3Normalize(
          {side * x, y, std::sqrt(std::max(1.0f - x * x - y * y, 0.01f))});
    };
    const auto place = [&](Vector2 at) {
      return Vector3Add(middle,
                        Vector3Scale(normal(at), (1.0f + off) * radius));
    };
    Vector2 mean{};
    for (const Vector2 corner : piece.outline) {
      mean = Vector2Add(
          mean, Vector2Scale(corner,
                             1.0f / static_cast<float>(piece.outline.size())));
    }
    for (std::size_t i = 0; i < piece.outline.size(); ++i) {
      const Vector2 a = piece.outline[i];
      const Vector2 b = piece.outline[(i + 1) % piece.outline.size()];
      out.Add(place(mean), place(a), place(b), normal(mean), normal(a),
              normal(b), GetColor(piece.color), bone);
    }
  };
  for (const FacePiece& piece : EyePieces(figures, pick)) {
    add(piece, figures.face().eye(), 1.0f);
    add(piece, figures.face().eye(), -1.0f);
  }
  for (const FacePiece& piece : MouthPieces(figures, pick)) {
    add(piece, figures.face().mouth(), 1.0f);
  }
  return out.empty() ? Mesh{} : out.Upload();
}

monsters::Body Fattened(monsters::Body body, float girth) {
  // Of the added radius that goes downward.
  constexpr float kHangs = 0.5f;
  const auto trunk = [](std::string_view bone) {
    return bone == "Hips" || bone.starts_with("Spine");
  };
  const auto by = [&](std::string_view bone) {
    const float share = trunk(bone)               ? 1.0f
                        : bone == "Neck"          ? 0.5f
                        : bone.ends_with("UpLeg") ? 0.35f
                                                  : 0.0f;
    return 1.0f + share * (girth - 1.0f);
  };
  float widest = 0.0f;
  for (const figures::Part& part : body.parts()) {
    if (trunk(part.bone())) {
      widest = std::max({widest, part.start_radius(), part.size().x()});
    }
  }
  const auto move = [&](std::string_view bone, figures::Offset& offset) {
    offset.set_x(offset.x() * by(bone));
    offset.set_y(offset.y() * by(bone));
    if (trunk(bone)) {
      offset.set_y(offset.y() - kHangs * (girth - 1.0f) * widest);
    }
  };
  for (figures::Part& part : *body.mutable_parts()) {
    const std::string& start = part.from().empty() ? part.bone() : part.from();
    if (by(start) == 1.0f && by(part.to()) == 1.0f) {
      continue;
    }
    if (part.shape() == figures::Part::SHAPE_LIMB) {
      part.set_start_radius(part.start_radius() * by(start));
      part.set_end_radius(part.end_radius() * by(part.to()));
      move(part.to(), *part.mutable_to_offset());
    } else if (part.shape() == figures::Part::SHAPE_BALL) {
      part.mutable_size()->set_x(part.size().x() * by(start));
      part.mutable_size()->set_y(part.size().y() * by(start));
    }
    move(start, *part.mutable_from_offset());
  }
  return body;
}

void Dress(Model& model, const std::vector<figures::Part>& parts, float metre,
           float blend, const HeadShape& head, std::optional<Color> half) {
  const Mesh mesh = Build(model, parts, metre, blend, head, half);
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

Mesh Sewn(std::span<const SkinCorner> corners, bool boned) {
  Builder out;
  for (const SkinCorner& corner : corners) {
    out.Add(corner);
  }
  return out.Upload(boned);
}

Mesh Loosened(const Model& model, const std::vector<figures::Part>& parts,
              float metre, int bone, float scale) {
  Builder out = Shaped(model, parts, metre, 0.0f, {});
  out.Rebase(model.skeleton.bindPose[bone].translation, scale);
  return out.Upload(false);
}

}  // namespace nanommo
