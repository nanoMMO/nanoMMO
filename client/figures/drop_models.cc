#include "client/figures/drop_models.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>
#include "absl/base/no_destructor.h"

#include "client/figures/swords.h"

namespace nanommo {

namespace {

constexpr int kMostCopies = 3;

// Meters. A shorter item is drawn larger than it is.
constexpr float kLeast = 0.32f;
constexpr float kOfItsLength = 0.6f;
// Of a weapon, whose length stays as it is held.
constexpr float kThicker = 1.5f;
constexpr float kMountLength = 0.6f;

constexpr std::array<uint32_t, 2> kHeaps = {10, 60};
constexpr std::array<int, 3> kCoins = {5, 13, 26};
constexpr float kCoin = 0.062f;
constexpr float kCoinThick = 0.017f;

// Marks a surface that shines by day and night in world.frag.
constexpr unsigned char kStarAlpha = 249;
constexpr float kStarSize = 0.13f;

void Transform(std::vector<Face>& faces, const Matrix& to) {
  for (Face& face : faces) {
    for (Vector3 Face::*corner : {&Face::a, &Face::b, &Face::c}) {
      face.*corner = Vector3Transform(face.*corner, to);
    }
  }
}

void Transform(Characters::ItemFaces& faces, const Matrix& to) {
  Transform(faces.faces, to);
  Transform(faces.glowing, to);
}

std::vector<Vector3> CornersIn(const Characters::ItemFaces& faces) {
  std::vector<Vector3> corners;
  for (const std::vector<Face>* some : {&faces.faces, &faces.glowing}) {
    for (const Face& face : *some) {
      corners.insert(corners.end(), {face.a, face.b, face.c});
    }
  }
  return corners;
}

BoundingBox BoxOf(const Characters::ItemFaces& faces) {
  constexpr float kFar = std::numeric_limits<float>::max();
  BoundingBox box{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
  for (const Vector3& corner : CornersIn(faces)) {
    box.min = Vector3Min(box.min, corner);
    box.max = Vector3Max(box.max, corner);
  }
  return box;
}

void Center(Characters::ItemFaces& faces) {
  const BoundingBox box = BoxOf(faces);
  Transform(faces, MatrixTranslate(-(box.min.x + box.max.x) / 2.0f, -box.min.y,
                                   -(box.min.z + box.max.z) / 2.0f));
}

// Slope of the edge of the lower convex hull below `middle`, where a body with
// this side view comes to rest.
//
//      _______|____
//     |_    middle |
//       \_________/   <- the edge
//
float RestingSlope(std::vector<Vector2> points, float middle) {
  std::ranges::sort(points, [](const Vector2& a, const Vector2& b) {
    return a.x != b.x ? a.x < b.x : a.y < b.y;
  });
  std::vector<Vector2> hull;
  for (const Vector2& point : points) {
    while (hull.size() >= 2) {
      const Vector2& a = hull[hull.size() - 2];
      const Vector2& b = hull.back();
      if ((b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x) > 0) {
        break;
      }
      hull.pop_back();
    }
    hull.push_back(point);
  }
  for (std::size_t i = 1; i < hull.size(); ++i) {
    const float across = hull[i].x - hull[i - 1].x;
    if (hull[i].x >= middle && across > 0.0f) {
      return (hull[i].y - hull[i - 1].y) / across;
    }
  }
  return 0.0f;
}

void Settle(Characters::ItemFaces& faces) {
  constexpr float kMost = 0.5f;
  for (const bool along : {true, false}) {
    std::vector<Vector2> side;
    float middle = 0.0f;
    float weight = 0.0f;
    for (const Vector3& corner : CornersIn(faces)) {
      side.push_back({along ? corner.z : corner.x, corner.y});
    }
    for (std::size_t i = 0; i + 2 < side.size(); i += 3) {
      const float size = Vector2Distance(side[i], side[i + 1]) +
                         Vector2Distance(side[i + 1], side[i + 2]) + 0.001f;
      middle += size * (side[i].x + side[i + 1].x + side[i + 2].x) / 3.0f;
      weight += size;
    }
    const float tilt = std::clamp(
        std::atan(RestingSlope(side, middle / weight)), -kMost, kMost);
    Transform(faces, along ? MatrixRotateX(tilt) : MatrixRotateZ(-tilt));
  }
}

Color Dimmed(Color color, float share) {
  return ColorBrightness(color, -share);
}

void AddSlab(std::vector<Face>& faces, Vector3 middle, Vector3 size,
             Color color) {
  const auto corner = [&](int i) {
    // The top is a little smaller, as cloth rounds at a fold.
    const float in = (i & 2) != 0 ? 0.46f : 0.5f;
    return Vector3{middle.x + ((i & 1) != 0 ? in : -in) * size.x,
                   middle.y + ((i & 2) != 0 ? 0.5f : -0.5f) * size.y,
                   middle.z + ((i & 4) != 0 ? in : -in) * size.z};
  };
  constexpr std::array<std::array<int, 4>, 6> kSides = {{{0, 1, 3, 2},
                                                         {4, 5, 7, 6},
                                                         {0, 4, 6, 2},
                                                         {1, 5, 7, 3},
                                                         {2, 3, 7, 6},
                                                         {0, 1, 5, 4}}};
  for (const auto& side : kSides) {
    AddFacing(faces, corner(side[0]), corner(side[1]), corner(side[2]), middle,
              color);
    AddFacing(faces, corner(side[0]), corner(side[2]), corner(side[3]), middle,
              color);
  }
}

// From the end:
//
//      .--.
//     / @  \        the lining shows in the turns of the roll
//     \    /___     the loose edge lies on the ground
//      '--'
std::vector<Face> Rolled(const items::Look& look) {
  constexpr int kSides = 12;
  constexpr float kRadius = 0.095f;
  constexpr float kHalf = 0.27f;
  const items::Cloak& cloak = look.cloak();
  const Color cloth = GetColor(look.tint());
  const Color lining =
      GetColor(cloak.lining() != 0 ? cloak.lining() : look.tint());
  const Color trim = cloak.trim() != 0 ? GetColor(cloak.trim()) : lining;
  const Vector3 axis{0.0f, kRadius, 0.0f};
  const auto rim = [&](int i, float out, float x) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
    return Vector3{x, axis.y + kRadius * out * std::cos(turn),
                   kRadius * out * std::sin(turn)};
  };
  std::vector<Face> faces;
  const auto band = [&](int i, float from, float to, float out,
                        const Color& color) {
    AddFacing(faces, rim(i, out, from), rim(i + 1, out, from),
              rim(i + 1, out, to), axis, color);
    AddFacing(faces, rim(i, out, from), rim(i + 1, out, to), rim(i, out, to),
              axis, color);
  };
  for (int i = 0; i < kSides; ++i) {
    band(i, -kHalf, kHalf, 1.0f, i % 4 == 1 ? Dimmed(cloth, 0.12f) : cloth);
    for (const float side : {-1.0f, 1.0f}) {
      band(i, side * 0.15f - 0.018f, side * 0.15f + 0.018f, 1.12f, trim);
      // Rings from the rim to the middle, cloth and lining in turns.
      for (int ring = 0; ring < 3; ++ring) {
        const float outer = 1.0f - 0.33f * static_cast<float>(ring);
        const float inner = outer - 0.33f;
        const Color color = ring == 1 ? lining : Dimmed(cloth, 0.25f);
        const float end = side * kHalf;
        AddFacing(faces, rim(i, outer, end), rim(i + 1, outer, end),
                  rim(i + 1, inner, end), axis, color);
        AddFacing(faces, rim(i, outer, end), rim(i + 1, inner, end),
                  rim(i, inner, end), axis, color);
      }
    }
  }
  AddSlab(faces, {0.0f, 0.012f, 0.11f}, {2.0f * kHalf, 0.024f, 0.2f}, cloth);
  AddSlab(faces, {0.0f, 0.013f, 0.205f}, {2.0f * kHalf, 0.027f, 0.03f}, trim);
  return faces;
}

float Dice(int coin, int salt) {
  uint32_t x = static_cast<uint32_t>(coin) * 0x9E3779B1u +
               static_cast<uint32_t>(salt) * 0x85EBCA77u;
  x ^= x >> 15;
  x *= 0x2C1B3C6Du;
  x ^= x >> 13;
  return static_cast<float>(x & 0xffff) / 65536.0f;
}

void AddCoin(std::vector<Face>& faces, Vector3 at, Vector3 lean, Color color) {
  constexpr int kSides = 8;
  const Matrix to =
      MatrixMultiply(MatrixRotateXYZ(lean), MatrixTranslate(at.x, at.y, at.z));
  const Vector3 inside = Vector3Transform({0.0f, 0.0f, 0.0f}, to);
  const auto rim = [&](int i, float out, float up) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
    return Vector3Transform({kCoin * out * std::sin(turn), up * kCoinThick,
                             kCoin * out * std::cos(turn)},
                            to);
  };
  const Vector3 top = Vector3Transform({0.0f, 0.42f * kCoinThick, 0.0f}, to);
  const Color edge = ColorBrightness(color, -0.22f);
  const Color face = ColorBrightness(color, 0.12f);
  for (int i = 0; i < kSides; ++i) {
    AddFacing(faces, rim(i, 1.0f, -0.5f), rim(i + 1, 1.0f, -0.5f),
              rim(i + 1, 1.0f, 0.5f), inside, edge);
    AddFacing(faces, rim(i, 1.0f, -0.5f), rim(i + 1, 1.0f, 0.5f),
              rim(i, 1.0f, 0.5f), inside, edge);
    AddFacing(faces, rim(i, 1.0f, 0.5f), rim(i + 1, 1.0f, 0.5f),
              rim(i, 0.72f, 0.5f), inside, color);
    AddFacing(faces, rim(i + 1, 1.0f, 0.5f), rim(i + 1, 0.72f, 0.5f),
              rim(i, 0.72f, 0.5f), inside, color);
    AddFacing(faces, rim(i, 0.72f, 0.42f), rim(i + 1, 0.72f, 0.42f), top,
              inside, face);
  }
}

int HeapOf(uint32_t gold) {
  return static_cast<int>(std::ranges::count_if(
      kHeaps, [&](uint32_t from) { return gold >= from; }));
}

std::vector<Face> Star() {
  constexpr float kWaist = 0.13f;
  constexpr Color kWhite{255, 250, 235, kStarAlpha};
  std::vector<Face> faces;
  for (int i = 0; i < 4; ++i) {
    const auto spoke = [&](float eighths, float out) {
      const float turn = 2.0f * PI * (static_cast<float>(i) + eighths) / 4.0f;
      return Vector3{out * std::sin(turn), out * std::cos(turn), 0.0f};
    };
    AddFacing(faces, {0.0f, 0.0f, 0.0f}, spoke(-0.5f, kWaist),
              spoke(0.0f, i % 2 == 0 ? 1.0f : 0.62f), {0.0f, 0.0f, -1.0f},
              kWhite);
    AddFacing(faces, {0.0f, 0.0f, 0.0f}, spoke(0.0f, i % 2 == 0 ? 1.0f : 0.62f),
              spoke(0.5f, kWaist), {0.0f, 0.0f, -1.0f}, kWhite);
  }
  return faces;
}

Mesh Upload(const std::vector<Face>& faces) {
  Triangles triangles;
  for (const Face& face : faces) {
    triangles.Add(face.a, face.b, face.c, face.color);
  }
  return triangles.Upload();
}

int CopiesOf(const LyingDrop& drop) {
  return static_cast<int>(std::clamp<uint32_t>(drop.count, 1, kMostCopies));
}

// Side by side, each turned another way.
Characters::ItemFaces Copied(const Characters::ItemFaces& one, int copies) {
  if (copies <= 1) {
    return one;
  }
  const BoundingBox box = BoxOf(one);
  const Vector3 size = Vector3Subtract(box.max, box.min);
  const float apart = 0.5f * std::min(size.x, size.z) + 0.16f * size.z;
  Characters::ItemFaces all{.light = one.light};
  for (int i = 0; i < copies; ++i) {
    const float way =
        2.0f * PI * static_cast<float>(i) / static_cast<float>(copies);
    Characters::ItemFaces copy = one;
    Transform(copy, MatrixMultiply(MatrixRotateY(way + 0.5f * Dice(i, 1)),
                                   MatrixTranslate(apart * std::cos(way), 0.0f,
                                                   -apart * std::sin(way))));
    all.faces.insert(all.faces.end(), copy.faces.begin(), copy.faces.end());
    all.glowing.insert(all.glowing.end(), copy.glowing.begin(),
                       copy.glowing.end());
  }
  return all;
}

bool IsWeapon(const items::Item& item) {
  const items::Look& look = item.look();
  return look.has_sword() || look.has_polearm() || look.has_axe() ||
         look.has_mace() || look.has_staff();
}

}  // namespace

void LayDown(const items::Item& item, Characters::ItemFaces& faces) {
  const items::Look& look = item.look();
  if (look.has_cloak()) {
    faces = {.faces = Rolled(look)};
  }
  if (faces.faces.empty()) {
    return;
  }
  float longest = 0.0f;
  if (Forged(look)) {
    const float thicker = IsWeapon(item) ? kThicker : 1.0f;
    Transform(faces, MatrixMultiply(MatrixScale(thicker, 1.0f, thicker),
                                    MatrixRotateX(90.0f * DEG2RAD)));
    Settle(faces);
  } else if (item.equip().slot() == items::SLOT_BODY ||
             item.equip().slot() == items::SLOT_LEGS) {
    constexpr float kFlat = 0.4f;
    Transform(faces, MatrixMultiply(MatrixScale(1.0f, 1.0f, kFlat),
                                    MatrixRotateX(-90.0f * DEG2RAD)));
  } else if (item.has_mount()) {
    longest = kMountLength;
  }
  const BoundingBox box = BoxOf(faces);
  const float length = std::max(box.max.x - box.min.x, box.max.z - box.min.z);
  if (longest <= 0.0f) {
    longest = std::max(length, kLeast + kOfItsLength * length);
  }
  const float scale = longest / std::max(length, 0.01f);
  Transform(faces, MatrixScale(scale, scale, scale));
  Center(faces);
}

Matrix HeadDown(const items::Item& item, const BoundingBox& lying) {
  if (!IsWeapon(item)) {
    return MatrixIdentity();
  }
  constexpr float kUpright = 62.0f;
  const float length = lying.max.z - lying.min.z;
  // A blunt head rests on the ground.
  const float sunk = item.look().has_mace() ? 0.02f : 0.09f;
  return MatrixMultiply(
      MatrixTranslate(0.0f, -0.5f * (lying.max.y + lying.min.y),
                      -lying.max.z + sunk * length),
      MatrixRotateX(kUpright * DEG2RAD));
}

std::vector<Face> CoinHeap(uint32_t gold) {
  const int coins = kCoins[HeapOf(gold)];
  const float wide = 0.055f * std::sqrt(static_cast<float>(coins));
  const float high = 0.024f * std::sqrt(static_cast<float>(coins));
  std::vector<Face> faces;
  for (int i = 0; i < coins; ++i) {
    // Even over the area, from the rim in.
    const float share =
        std::sqrt((static_cast<float>(coins - i) - 0.5f) / coins);
    const float turn = 2.39996f * static_cast<float>(i);
    const float over = high * (1.0f - share);
    const float lean = 0.75f * share + 0.3f * (Dice(i, 1) - 0.5f);
    const bool flat = share > 0.75f && Dice(i, 2) < 0.6f;
    const Color color =
        ColorLerp({226, 164, 38, 255}, {250, 205, 84, 255}, Dice(i, 3));
    // Leans out from the middle of the heap.
    const Vector3 leans = flat ? Vector3{0.0f, 0.0f, 0.0f}
                               : Vector3{0.6f * lean * std::cos(turn), 0.0f,
                                         -0.6f * lean * std::sin(turn)};
    AddCoin(faces,
            {wide * share * std::sin(turn),
             0.5f * kCoinThick + (flat ? 0.0f : over + 0.012f),
             wide * share * std::cos(turn)},
            leans, color);
  }
  return faces;
}

DropModels::DropModels(ItemTable items, FacesOf faces, Shader shader)
    : items_(std::move(items)),
      faces_(std::move(faces)),
      shader_(shader),
      emission_(GetShaderLocation(shader, "emission")),
      rimmed_(GetShaderLocation(shader, "rimmed")),
      star_(Upload(Star())) {}

DropModels::~DropModels() {
  UnloadMesh(star_);
  for (auto& [key, shape] : shapes_) {
    UnloadMesh(shape.mesh);
    if (shape.glowing) {
      UnloadMesh(*shape.glowing);
    }
  }
}

const DropModels::Shape& DropModels::Of(const LyingDrop& drop) const {
  const Key key = drop.item == 0 ? Key{0, HeapOf(drop.count)}
                                 : Key{drop.item, CopiesOf(drop)};
  const auto known = shapes_.find(key);
  if (known != shapes_.end()) {
    return known->second;
  }
  Characters::ItemFaces faces;
  if (drop.item == 0) {
    faces.faces = CoinHeap(drop.count);
  } else {
    faces = faces_(drop.item);
    if (const auto item = items_.by_id.find(drop.item);
        item != items_.by_id.end()) {
      LayDown(item->second, faces);
    }
    faces = Copied(faces, CopiesOf(drop));
  }
  if (faces.faces.empty()) {
    AddSlab(faces.faces, {0.0f, 0.1f, 0.0f}, {0.2f, 0.2f, 0.2f}, BROWN);
  }
  Shape shape{.mesh = Upload(faces.faces),
              .light = faces.light,
              .box = BoxOf(faces),
              .planted = MatrixIdentity()};
  shape.planted_top = shape.box.max.y;
  if (const auto item = items_.by_id.find(drop.item);
      item != items_.by_id.end() && IsWeapon(item->second)) {
    shape.planted = HeadDown(item->second, shape.box);
    shape.planted_top =
        Vector3Transform({0.0f, 0.0f, shape.box.min.z}, shape.planted).y;
  }
  if (!faces.glowing.empty()) {
    shape.glowing = Upload(faces.glowing);
  }
  return shapes_.emplace(key, shape).first->second;
}

float DropModels::TopOf(const LyingDrop& drop) const {
  const Shape& shape = Of(drop);
  return drop.soft ? shape.planted_top : shape.box.max.y;
}

Matrix DropModels::At(const LyingDrop& drop, const Shape& shape) {
  const Matrix placed = MatrixMultiply(
      MatrixMultiply(MatrixScale(drop.size, drop.size, drop.size),
                     QuaternionToMatrix(drop.turn)),
      MatrixTranslate(drop.at.x, drop.at.y, drop.at.z));
  return drop.soft ? MatrixMultiply(shape.planted, placed) : placed;
}

void DropModels::Begin() const {
  constexpr std::array<float, 4> kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
  constexpr std::array<float, 4> kNone{};
  rlDrawRenderBatchActive();
  rlEnableShader(shader_.id);
  rlSetUniform(shader_.locs[SHADER_LOC_COLOR_DIFFUSE], kWhite.data(),
               SHADER_UNIFORM_VEC4, 1);
  rlSetVertexAttributeDefault(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT,
                              kNone.data(), RL_SHADER_ATTRIB_VEC4, 4);
  rlActiveTextureSlot(0);
  rlEnableTexture(rlGetTextureIdDefault());
  // Shaded as a held item is, which keeps more of its color in a print.
  constexpr float kFigure = 1.0f;
  rlSetUniform(rimmed_, &kFigure, SHADER_UNIFORM_FLOAT, 1);
}

void DropModels::Place(const Matrix& at) const {
  const Matrix view =
      MatrixMultiply(rlGetMatrixTransform(), rlGetMatrixModelview());
  rlSetUniformMatrix(
      shader_.locs[SHADER_LOC_MATRIX_MVP],
      MatrixMultiply(MatrixMultiply(at, view), rlGetMatrixProjection()));
  rlSetUniformMatrix(shader_.locs[SHADER_LOC_MATRIX_MODEL], at);
  rlSetUniformMatrix(shader_.locs[SHADER_LOC_MATRIX_NORMAL],
                     MatrixTranspose(MatrixInvert(at)));
}

void DropModels::Light(float emission) const {
  rlSetUniform(emission_, &emission, SHADER_UNIFORM_FLOAT, 1);
}

void DropModels::End() const {
  constexpr float kLand = 0.0f;
  rlSetUniform(rimmed_, &kLand, SHADER_UNIFORM_FLOAT, 1);
  rlDisableVertexArray();
  rlDisableTexture();
  rlDisableShader();
}

DropModels::Work DropModels::Draw(const std::vector<LyingDrop>& drops,
                                  const Filter& shown) const {
  // Kept, since it is filled several times a frame.
  static thread_local absl::NoDestructor<
      std::vector<std::pair<const Shape*, const LyingDrop*>>>
      kept;
  auto& seen = *kept;
  seen.clear();
  for (const LyingDrop& drop : drops) {
    if (shown(drop.at)) {
      seen.emplace_back(&Of(drop), &drop);
    }
  }
  Work work;
  if (seen.empty()) {
    return work;
  }
  std::ranges::sort(seen);
  Begin();
  const Mesh* bound = nullptr;
  const auto draw = [&](const Mesh& mesh) {
    if (bound != &mesh) {
      rlEnableVertexArray(mesh.vaoId);
      bound = &mesh;
    }
    rlDrawVertexArray(0, mesh.vertexCount);
    ++work.draws;
    work.triangles += mesh.triangleCount;
  };
  for (const auto& [shape, drop] : seen) {
    Place(At(*drop, *shape));
    draw(shape->mesh);
    if (shape->glowing) {
      Light(shape->light);
      draw(*shape->glowing);
      Light(0.0f);
    }
  }
  End();
  return work;
}

DropModels::Work DropModels::DrawGlints(const std::vector<LyingDrop>& drops,
                                        const Camera3D& camera,
                                        const Filter& shown) const {
  Work work;
  for (const LyingDrop& drop : drops) {
    if (drop.glint < 0.0f || !shown(drop.at)) {
      continue;
    }
    if (work.draws == 0) {
      Begin();
      rlEnableVertexArray(star_.vaoId);
    }
    const Shape& shape = Of(drop);
    const BoundingBox& box = shape.box;
    const float along = std::lerp(0.8f, 0.2f, drop.glint);
    const Vector3 over =
        Vector3Transform({std::lerp(box.min.x, box.max.x, 0.5f), box.max.y,
                          std::lerp(box.min.z, box.max.z, along)},
                         At(drop, shape));
    const Vector3 to = Vector3Normalize(Vector3Subtract(camera.position, over));
    const Vector3 right =
        Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, to));
    const Vector3 up = Vector3CrossProduct(to, right);
    const float size = kStarSize * std::sin(PI * drop.glint);
    const Vector3 at = Vector3Add(over, Vector3Scale(to, 0.05f));
    Place({right.x * size, up.x * size, to.x * size, at.x, right.y * size,
           up.y * size, to.y * size, at.y, right.z * size, up.z * size,
           to.z * size, at.z, 0.0f, 0.0f, 0.0f, 1.0f});
    rlDrawVertexArray(0, star_.vertexCount);
    ++work.draws;
    work.triangles += star_.triangleCount;
  }
  if (work.draws > 0) {
    End();
  }
  return work;
}

}  // namespace nanommo
