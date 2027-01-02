#include "client/figures/cloaks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/corner_marks.h"
#include "client/figures/emblems.h"
#include "client/render/spread.h"

namespace nanommo {

namespace {

float SmoothStep(float from, float to, float value) {
  const float share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return share * share * (3.0f - 2.0f * share);
}

// A row of the mantle round the neck, in meters from it. It turns this far to
// each side from the back, and rises this much over the shoulders.
struct Ring {
  float turn;
  float wide;
  float deep;
  float high;
  float rise;
};

constexpr std::array<Ring, Cloth::kMantle> kRings = {{
    {.turn = 2.75f, .wide = 0.1f, .deep = 0.1f, .high = 0.045f, .rise = -0.01f},
    {.turn = 2.1f, .wide = 0.19f, .deep = 0.14f, .high = 0.0f, .rise = 0.065f},
    {.turn = 1.75f,
     .wide = 0.29f,
     .deep = 0.17f,
     .high = -0.13f,
     .rise = 0.12f},
}};

constexpr int kAcross = Cloth::kAcross;
constexpr int kDown = Cloth::kDown;
constexpr int kCarried = Cloth::kMantle * kAcross;

constexpr std::size_t kAlone = 6;
// A cloak, which is shaded as a figure above 0.5, with less gleam.
constexpr float kRimmed = 0.6f;

constexpr float kSeen = 60.0f;
constexpr float kClose = 18.0f;
// Meters in a frame, and m/s, past which the wearer was put elsewhere.
constexpr float kJump = 1.0f;
constexpr float kLeap = 60.0f;

// Radians. Lift in a gale, and in still air.
constexpr float kLifted = 1.15f;
constexpr float kHanging = 0.05f;
// Radians. Lift and ripple around one who treads water.
constexpr float kBuoyant = 0.3f;
constexpr float kDrifts = 0.12f;
// m/s of air for 63% of kLifted.
constexpr float kLifts = 4.5f;
// m/s of air, past a gallop, over which the lift goes to kStraight.
constexpr Vector2 kStorm{11.0f, 17.0f};
constexpr float kStraight = 1.35f;
// Share of the air along the cloth in a fall that lifts it too.
constexpr float kBillows = 0.6f;
// Radians per m/s of air from the side and per rad/s of turning.
constexpr float kSideways = 0.05f;
constexpr float kLags = 0.07f;
constexpr float kMostSway = 0.35f;
// Radians at the hem, in still air and in a gale.
constexpr float kStillRipple = 0.03f;
constexpr float kRipple = 0.13f;
// Per second.
constexpr float kRoomDrops = 0.8f;

// Meters.
constexpr float kLoose = 0.025f;
// Half the width of the cloth under the mantle.
constexpr float kShoulders = 0.26f;
// Share of a point's room that the neighbors take.
constexpr float kSpread = 0.7f;
// Meters under and beside a weapon on the back, and the slope from there out.
constexpr float kUnder = 0.012f;
constexpr float kBeside = 0.03f;
constexpr float kSwell = 2.5f;
constexpr float kFree = 10.0f;
// In meters, to each side of the spine.
constexpr float kBroad = 0.25f;

// The cloth that is drawn, finer than the points that move, with a face for
// the lining. Two columns and rows lie close together beside the trim.
constexpr int kColumns = 37;
constexpr int kRows = 23;
constexpr int kFace = kColumns * kRows;

// In meters.
constexpr float kThick = 0.008f;
constexpr float kFoldWide = 0.13f;
constexpr float kFoldDeep = 0.05f;
constexpr float kTrim = 0.035f;
// Height in meters over the feet at which the hem takes the mud.
constexpr float kHem = 0.18f;
constexpr float kMantled = static_cast<float>(Cloth::kMantle - 1) / (kDown - 1);

// An emblem's half size, and how far the middle is below the neck. A piece of
// it is about as wide as the cloth's quads and lies this far off them.
constexpr float kEmblem = 0.21f;
constexpr float kEmblemDown = 0.66f;
constexpr float kPiece = 0.026f;
constexpr float kSewn = 0.007f;

struct Colors {
  Color cloth;
  Color lining;
  Color trim;
  Color thread;
};

Colors ColorsOf(const items::Cloak& cloak, Color cloth) {
  return {cloth,
          cloak.lining() != 0 ? GetColor(cloak.lining())
                              : ColorBrightness(cloth, -0.4f),
          cloak.trim() != 0 ? GetColor(cloak.trim()) : cloth,
          cloak.thread() != 0 ? GetColor(cloak.thread()) : EmblemInk(cloth)};
}

// From 0 to 1 over `count` lines, with a band of `edge` at the end, and at the
// start too with `both`.
float Line(int i, int count, float edge, bool both) {
  constexpr float kGap = 0.001f;
  const int last = count - 1;
  if (both && i > last / 2) {
    return 1.0f - Line(last - i, count, edge, both);
  }
  if (both) {
    return i < 2 ? edge * i
                 : std::lerp(edge + kGap, 1.0f - edge - kGap,
                             static_cast<float>(i - 2) / (last - 4));
  }
  return i == last ? 1.0f
                   : (1.0f - edge) * std::min(1.0f, static_cast<float>(i) /
                                                        (last - 2)) -
                         (i == last - 2 ? kGap : 0.0f);
}

std::array<float, kColumns> ColumnsOf(const items::Cloak& cloak) {
  std::array<float, kColumns> across;
  for (int column = 0; column < kColumns; ++column) {
    across[column] = Line(column, kColumns, kTrim / cloak.width(), true);
  }
  return across;
}

std::array<float, kRows> RowsOf(const items::Cloak& cloak) {
  std::array<float, kRows> down;
  for (int row = 0; row < kRows; ++row) {
    down[row] = Line(row, kRows, kTrim / cloak.length(), false);
  }
  return down;
}

// The line before `at` and the share of the way to the next.
template <std::size_t kCount>
std::pair<int, float> Between(const std::array<float, kCount>& lines,
                              float at) {
  const auto next =
      std::upper_bound(lines.begin() + 1, lines.end() - 1, at) - lines.begin();
  const float from = lines[next - 1];
  return {static_cast<int>(next) - 1,
          std::clamp((at - from) / (lines[next] - from), 0.0f, 1.0f)};
}

// Along a curve through `count` points, `stride` apart.
Vector3 Along(const Vector3* points, int count, int stride, float share) {
  const float at = share * (count - 1);
  const int i = std::min(static_cast<int>(at), count - 2);
  const float t = at - i;
  const Vector3& a = points[std::max(i - 1, 0) * stride];
  const Vector3& b = points[i * stride];
  const Vector3& c = points[(i + 1) * stride];
  const Vector3& d = points[std::min(i + 2, count - 1) * stride];
  const float t2 = t * t;
  const float t3 = t2 * t;
  return a * (-0.5f * t3 + t2 - 0.5f * t) + b * (1.5f * t3 - 2.5f * t2 + 1.0f) +
         c * (-1.5f * t3 + 2.0f * t2 + 0.5f * t) + d * (0.5f * t3 - 0.5f * t2);
}

std::vector<Vector3> NormalsOf(const Vector3* points) {
  std::vector<Vector3> normals(kFace);
  for (int i = 0; i < kFace; ++i) {
    const int column = i % kColumns;
    const Vector3 across = points[column < kColumns - 1 ? i + 1 : i] -
                           points[column > 0 ? i - 1 : i];
    const Vector3 down = points[i + kColumns < kFace ? i + kColumns : i] -
                         points[i >= kColumns ? i - kColumns : i];
    normals[i] = Vector3Normalize(Vector3CrossProduct(down, across));
  }
  return normals;
}

// A figure's limbs as seen from behind, for how far back they reach. Pushed out
// of a limb's nearest side, a fast arm would leave the cloth in front of it.
class Back {
 public:
  explicit Back(const Torso& torso);

  /// Nearly level when the figure leans, since the cloth hangs down.
  Vector3 rear() const { return rear_; }

  /// Toward the left shoulder.
  Vector3 side() const { return side_; }

  /// In meters, how far back a point has to go to be `loose` off the limbs.
  float Push(Vector3 point, float loose) const;

  /// In meters, how far in a point has to go to be under what's slung over it.
  /// Beside that it stays off the limbs, which an elbow in a run needs. On a
  /// mount there's no room below, and the cloth that hangs lower in still air,
  /// by the height over the neck, streams out from under it.
  float Pull(Vector3 point, float hangs) const;

 private:
  struct Strap {
    Vector2 from;
    Vector2 along;
    float length;
    float depth;
    float slope;
    float wide;
    float low;
  };

  struct Shade {
    Vector2 from;
    Vector2 along;
    float length;
    float depth;
    float slope;
    float radius;
    Vector2 low;
    Vector2 high;
  };

  /// How far back the limbs reach at a place, or `depth` when that's farther.
  float Farthest(Vector2 at, float loose, float depth) const;

  Vector3 middle_;
  Vector3 rear_;
  Vector3 side_;
  Vector3 up_;
  std::vector<Shade> shades_;
  std::array<Strap, 2> straps_;
  int strapped_ = 0;
};

// How low a line reaches on the back, and not beside it.
float LowOf(Vector2 from, Vector2 to) {
  const auto [low, high] =
      std::minmax(from, to, [](Vector2 a, Vector2 b) { return a.y < b.y; });
  const float past = std::abs(low.x) - kBroad;
  const float across = std::max(std::abs(low.x - high.x), 0.0001f);
  return std::lerp(low.y, high.y, std::clamp(past / across, 0.0f, 1.0f));
}

Back::Back(const Torso& torso) : middle_(torso.neck) {
  const Vector3 back =
      Vector3CrossProduct(torso.neck - torso.hips, torso.left - torso.right);
  rear_ = Vector3Normalize({back.x, 0.3f * back.y, back.z});
  side_ = Vector3Normalize(torso.left - torso.right);
  up_ = Vector3Normalize(Vector3CrossProduct(rear_, side_));
  side_ = Vector3CrossProduct(up_, rear_);
  for (const Limb& limb : torso.limbs) {
    const Vector3 from = limb.from - middle_;
    const Vector3 way = limb.to - limb.from;
    const Vector2 start{Vector3DotProduct(from, side_),
                        Vector3DotProduct(from, up_)};
    const Vector2 across{Vector3DotProduct(way, side_),
                         Vector3DotProduct(way, up_)};
    const float length = std::max(Vector2Length(across), 0.0001f);
    const Vector2 end = Vector2Add(start, across);
    shades_.push_back({.from = start,
                       .along = Vector2Scale(across, 1.0f / length),
                       .length = length,
                       .depth = Vector3DotProduct(from, rear_),
                       .slope = Vector3DotProduct(way, rear_) / length,
                       .radius = limb.radius,
                       .low = Vector2Min(start, end),
                       .high = Vector2Max(start, end)});
  }
  for (const std::optional<Slung>& slung : torso.slung) {
    if (!slung) {
      continue;
    }
    const Vector3 from = slung->from - middle_;
    const Vector3 way = slung->to - slung->from;
    const Vector2 across{Vector3DotProduct(way, side_),
                         Vector3DotProduct(way, up_)};
    const float length = std::max(Vector2Length(across), 0.0001f);
    const Vector2 start{Vector3DotProduct(from, side_),
                        Vector3DotProduct(from, up_)};
    straps_[strapped_++] = {
        .from = start,
        .along = Vector2Scale(across, 1.0f / length),
        .length = length,
        .depth = Vector3DotProduct(from, rear_) - slung->thick - kUnder,
        .slope = Vector3DotProduct(way, rear_) / length,
        .wide = slung->wide + kBeside,
        .low = torso.mount
                   ? LowOf(start, Vector2Add(start, across)) - slung->wide
                   : -kFree};
  }
}

float Back::Pull(Vector3 point, float hangs) const {
  if (strapped_ == 0) {
    return 0.0f;
  }
  const Vector3 from = point - middle_;
  const Vector2 at{Vector3DotProduct(from, side_),
                   Vector3DotProduct(from, up_)};
  const float depth = Vector3DotProduct(from, rear_);
  float pull = 0.0f;
  for (int i = 0; i < strapped_; ++i) {
    const Strap& strap = straps_[i];
    const Vector2 off = Vector2Subtract(at, strap.from);
    const float along =
        std::clamp(Vector2DotProduct(off, strap.along), 0.0f, strap.length);
    const float beside =
        Vector2Length(Vector2Subtract(off, Vector2Scale(strap.along, along)));
    const float swell =
        kSwell * std::max({beside - strap.wide, strap.low - hangs, 0.0f});
    const float over = depth - strap.depth - strap.slope * along - swell;
    if (over > pull) {
      pull = std::max(pull,
                      swell > 0.0f
                          ? std::min(over, depth - Farthest(at, kLoose, 0.0f))
                          : over);
    }
  }
  return pull;
}

float Back::Push(Vector3 point, float loose) const {
  const Vector3 from = point - middle_;
  const Vector2 at{Vector3DotProduct(from, side_),
                   Vector3DotProduct(from, up_)};
  const float depth = Vector3DotProduct(from, rear_);
  return Farthest(at, loose, depth) - depth;
}

float Back::Farthest(Vector2 at, float loose, float depth) const {
  float farthest = depth;
  for (const Shade& shade : shades_) {
    const float radius = shade.radius + loose;
    if (at.x < shade.low.x - radius || at.x > shade.high.x + radius ||
        at.y < shade.low.y - radius || at.y > shade.high.y + radius) {
      continue;
    }
    const Vector2 off = Vector2Subtract(at, shade.from);
    const float foot = Vector2DotProduct(off, shade.along);
    const float beside = Vector2CrossProduct(off, shade.along);
    const float reach = radius * radius - beside * beside;
    if (reach <= 0.0f) {
      continue;
    }
    // The place along the limb whose round reaches the farthest back.
    const float along = std::clamp(
        foot +
            std::sqrt(reach / (1.0f + shade.slope * shade.slope)) * shade.slope,
        0.0f, shade.length);
    const float left = reach - (along - foot) * (along - foot);
    if (left > 0.0f) {
      farthest = std::max(farthest,
                          shade.depth + shade.slope * along + std::sqrt(left));
    }
  }
  return farthest;
}

template <typename Value, typename Mix>
Value At(const Stitch& stitch, const Value* cloth, const Mix& mix) {
  const Value* row = cloth + stitch.corner;
  return mix(mix(row[0], row[1], stitch.right),
             mix(row[kColumns], row[kColumns + 1], stitch.right), stitch.below);
}

void Fill(const Mesh& mesh, const std::vector<Vector3>& points,
          const Torso& torso, const items::Cloak& cloak, const Colors& colors,
          std::span<const Stitch> emblem) {
  auto* at = reinterpret_cast<Vector3*>(mesh.vertices);
  auto* out = reinterpret_cast<Vector3*>(mesh.normals);
  auto* color = reinterpret_cast<Color*>(mesh.colors);
  const float folds = std::round(cloak.width() / kFoldWide);
  const std::array<float, kColumns> across = ColumnsOf(cloak);
  const std::array<float, kRows> down = RowsOf(cloak);
  std::array<float, kColumns> waves;
  for (int column = 0; column < kColumns; ++column) {
    // Folds of one width all the way across would look ruled.
    const float off = across[column] - 0.5f;
    waves[column] =
        0.5f + 0.5f * std::cos(2.0f * PI *
                               (folds * off + 0.22f * std::sin(9.0f * off)));
  }
  for (int row = 0; row < kRows; ++row) {
    std::array<Vector3, kAcross> line;
    for (int i = 0; i < kAcross; ++i) {
      line[i] = Along(&points[i], kDown, kAcross, down[row]);
    }
    for (int column = 0; column < kColumns; ++column) {
      at[row * kColumns + column] =
          Along(line.data(), kAcross, 1, across[column]);
    }
  }
  const Back back(torso);
  const std::vector<Vector3> flat = NormalsOf(at);
  std::array<float, kFace> lit;
  for (int i = 0; i < kFace; ++i) {
    const float wave = waves[i % kColumns];
    const float deep = std::sqrt(std::clamp(
        (down[i / kColumns] - kMantled) / (1.0f - kMantled), 0.0f, 1.0f));
    at[i] = at[i] + flat[i] * (kFoldDeep * deep * wave);
    const float hangs = std::lerp(
        kRings.back().high, -cloak.length(),
        std::max(down[i / kColumns] - kMantled, 0.0f) / (1.0f - kMantled));
    at[i] = at[i] - back.rear() * back.Pull(at[i], hangs);
    lit[i] = std::lerp(1.0f, 0.62f + 0.38f * wave, deep);
  }
  const std::vector<Vector3> normals = NormalsOf(at);
  for (int i = 0; i < kFace; ++i) {
    const int column = i % kColumns;
    const bool trim =
        column < 2 || column > kColumns - 3 || i / kColumns > kRows - 3;
    out[i] = normals[i];
    out[kFace + i] = Vector3Negate(normals[i]);
    at[kFace + i] = at[i] - normals[i] * kThick;
    color[i] =
        ColorBrightness(trim ? colors.trim : colors.cloth, lit[i] - 1.0f);
    color[kFace + i] = ColorBrightness(colors.lining, 0.5f * (0.62f - lit[i]));
  }
  for (std::size_t i = 0; i < emblem.size(); ++i) {
    const std::size_t to = 2 * kFace + i;
    out[to] = Vector3Normalize(At(emblem[i], normals.data(), Vector3Lerp));
    at[to] = At(emblem[i], at, Vector3Lerp) + out[to] * kSewn;
    color[to] = ColorBrightness(
        colors.thread,
        At(emblem[i], lit.data(), [](float a, float b, float share) {
          return Lerp(a, b, share);
        }) - 1.0f);
  }
}

void Send(const Mesh& mesh) {
  const int count = mesh.vertexCount;
  UpdateMeshBuffer(mesh, 0, mesh.vertices, count * sizeof(Vector3), 0);
  UpdateMeshBuffer(mesh, 2, mesh.normals, count * sizeof(Vector3), 0);
  UpdateMeshBuffer(mesh, 3, mesh.colors, count * sizeof(Color), 0);
}

std::shared_ptr<Mesh> ClothMesh(std::span<const Stitch> emblem,
                                const items::Cloak& cloak) {
  std::vector<uint16_t> corners;
  const auto quad = [&corners](int a, int b, int c, int d) {
    for (const int corner : {a, b, c, a, c, d}) {
      corners.push_back(static_cast<uint16_t>(corner));
    }
  };
  for (int i = 0; i + kColumns < kFace; ++i) {
    if (i % kColumns < kColumns - 1) {
      quad(i, i + kColumns, i + kColumns + 1, i + 1);
      quad(kFace + i + 1, kFace + i + kColumns + 1, kFace + i + kColumns,
           kFace + i);
    }
  }
  for (int i = 0; i + kColumns < kFace; i += kColumns) {
    const int right = i + kColumns - 1;
    quad(kFace + i, kFace + i + kColumns, i + kColumns, i);
    quad(right, right + kColumns, kFace + right + kColumns, kFace + right);
  }
  for (int i = 0; i < kColumns - 1; ++i) {
    const int low = kFace - kColumns + i;
    quad(low, kFace + low, kFace + low + 1, low + 1);
    quad(kFace + i, i, i + 1, kFace + i + 1);
  }
  const int count = 2 * kFace + static_cast<int>(emblem.size());
  for (int i = 2 * kFace; i < count; i += 4) {
    quad(i, i + 1, i + 2, i + 3);
  }
  auto mesh = std::make_unique<Mesh>();
  mesh->vertexCount = count;
  mesh->triangleCount = static_cast<int>(corners.size() / 3);
  mesh->vertices = static_cast<float*>(MemAlloc(count * sizeof(Vector3)));
  mesh->normals = static_cast<float*>(MemAlloc(count * sizeof(Vector3)));
  mesh->colors = static_cast<unsigned char*>(MemAlloc(count * sizeof(Color)));
  mesh->indices = static_cast<uint16_t*>(
      MemAlloc(static_cast<unsigned int>(corners.size() * sizeof(uint16_t))));
  std::ranges::copy(corners, mesh->indices);
  mesh->tangents = static_cast<float*>(MemAlloc(count * sizeof(Vector4)));
  auto* marks = reinterpret_cast<Vector4*>(mesh->tangents);
  const auto mark = [marks](int at, int nth) {
    marks[at] = CornerMark(nth, kCleanMark);
  };
  // In meters on the cut.
  const std::array<float, kColumns> across = ColumnsOf(cloak);
  const std::array<float, kRows> down = RowsOf(cloak);
  const auto lay = [&](int at, int row, int column, int nth) {
    marks[at] = {across[column] * cloak.width(),
                 kHem + (1.0f - down[row]) * cloak.length(), 0.0f,
                 static_cast<float>(kCloakMark + nth)};
  };
  // The two faces are wound opposite ways.
  for (int i = 0; i < kFace; ++i) {
    const int row = i / kColumns;
    const int column = i % kColumns;
    lay(i, row, column, (row + column) % 3);
    lay(kFace + i, row, column, ((row - column) % 3 + 3) % 3);
  }
  for (int i = 2 * kFace; i < count; ++i) {
    mark(i, i % 4 == 3 ? 1 : i % 4);
  }
  UploadMesh(mesh.get(), true);
  return {mesh.release(), [](Mesh* old) {
            UnloadMesh(*old);
            delete old;
          }};
}

}  // namespace

Vector2 PlaceOf(const Stitch& stitch, const items::Cloak& cloak) {
  const std::array<float, kColumns> across = ColumnsOf(cloak);
  const std::array<float, kRows> down = RowsOf(cloak);
  const int column = stitch.corner % kColumns;
  const int row = stitch.corner / kColumns;
  return {std::lerp(across[column], across[column + 1], stitch.right),
          std::lerp(down[row], down[row + 1], stitch.below)};
}

std::vector<Stitch> SewnOn(const items::Cloak& cloak) {
  const std::array<float, kColumns> across = ColumnsOf(cloak);
  const std::array<float, kRows> down = RowsOf(cloak);
  const float neck = -kRings.back().high;
  const float hangs = cloak.length() - neck;
  const float middle = (kEmblemDown - neck) / hangs;
  const float wide = std::lerp(2.0f * kShoulders, cloak.width(), middle);
  std::vector<Stitch> stitches;
  const auto sew = [&](Vector2 at) {
    const auto [column, right] = Between(across, 0.5f + kEmblem * at.x / wide);
    const auto [row, below] = Between(
        down, std::lerp(kMantled, 1.0f, middle - kEmblem * at.y / hangs));
    stitches.push_back({row * kColumns + column, right, below});
  };
  TraceEmblem(cloak.emblem(), [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
    if (Vector2CrossProduct(Vector2Subtract(c, a), Vector2Subtract(d, b)) <
        0.0f) {
      std::swap(b, d);
    }
    const auto pieces = [](Vector2 from, Vector2 to, Vector2 other,
                           Vector2 end) {
      const float longest =
          std::max(Vector2Distance(from, to), Vector2Distance(other, end));
      return std::max(static_cast<int>(std::ceil(kEmblem * longest / kPiece)),
                      1);
    };
    const int along = pieces(a, b, d, c);
    const int aside = pieces(b, c, a, d);
    const auto at = [&](int i, int k) {
      const float share = static_cast<float>(i) / static_cast<float>(along);
      return Vector2Lerp(Vector2Lerp(a, b, share), Vector2Lerp(d, c, share),
                         static_cast<float>(k) / static_cast<float>(aside));
    };
    for (int i = 0; i < along; ++i) {
      for (int k = 0; k < aside; ++k) {
        sew(at(i, k));
        sew(at(i + 1, k));
        sew(at(i + 1, k + 1));
        sew(at(i, k + 1));
      }
    }
  });
  return stitches;
}

Cloth::Cloth(const items::Cloak& cloak)
    : length_(cloak.length()),
      width_(cloak.width()),
      stiffness_(cloak.stiffness()) {}

void Cloth::Spring::Follow(float to, float rate, float damping, float seconds) {
  // The steps are stable up to a rate of 1 / seconds.
  const float steps = std::ceil(std::max(2.0f * rate * seconds, 1.0f));
  const float step = seconds / steps;
  for (int i = 0; i < static_cast<int>(steps); ++i) {
    speed += (rate * rate * (to - at) - 2.0f * damping * rate * speed) * step;
    at += speed * step;
  }
}

void Cloth::Drop() {
  lift_ = trail_ = sway_ = {};
  room_.fill(0.0f);
}

namespace {

// A place of the mantle, row by row, on shoulders of any width.
Vector3 OnShoulders(const Torso& torso, int row, float across) {
  const Vector3 left = Vector3Normalize(torso.left - torso.right);
  const Vector3 up = Vector3Normalize(torso.neck - torso.hips);
  const Ring& ring = kRings[row];
  const float turn = across * ring.turn;
  const float side = std::sin(turn);
  Vector3 at{ring.wide * side, ring.high + ring.rise * side * side,
             ring.deep * std::cos(turn)};
  if (row > 0) {
    const bool edge = row == Cloth::kMantle - 1;
    const float half = Vector3Distance(torso.left, torso.right) / 2.0f;
    const float joint = Vector3DotProduct(torso.left - torso.neck, up);
    const float top =
        joint + torso.shoulder * (edge ? 0.6f : 1.0f) + (edge ? 0.0f : 0.05f);
    at.x = side * (half + (edge ? torso.shoulder + 0.005f : 0.0f));
    at.y = ring.high + (top - ring.high) * side * side;
  }
  return torso.neck + left * at.x + up * at.y +
         Vector3CrossProduct(up, left) * at.z;
}

// Moves a step that would enter the mount along the animal's back.
Vector3 OverMount(const Limb& mount, Vector3 from, Vector3 to, Vector3 rear) {
  const Vector3 along = mount.to - mount.from;
  const float share = std::clamp(
      Vector3DotProduct(to - mount.from, along) / Vector3LengthSqr(along), 0.0f,
      1.0f);
  const Vector3 spine = mount.from + along * share;
  const float beside = std::hypot(to.x - spine.x, to.z - spine.z);
  if (beside >= mount.radius) {
    return to;
  }
  const float top =
      spine.y + std::sqrt(mount.radius * mount.radius - beside * beside);
  if (to.y >= top) {
    return to;
  }
  const float step = Vector3Distance(from, to);
  const float drop = std::min(std::abs(from.y - top), step);
  const float slide = std::sqrt(step * step - drop * drop);
  Vector3 over = to + rear * (slide - Vector3DotProduct(to - from, rear));
  over.y = top;
  return over;
}

}  // namespace

void Cloth::Update(const Torso& torso, Vector3 air, float turn, float seconds) {
  // Longer steps would make the springs overshoot.
  seconds = std::min(seconds, 0.05f);
  const Back behind(torso);
  const Vector3 rear = behind.rear();
  const Vector3 side = behind.side();
  // Along the body once it lies down.
  const Vector3 body = Vector3Normalize(torso.hips - torso.neck);
  const Vector3 hangs = Vector3Normalize(
      Vector3Lerp(body, {0.0f, -1.0f, 0.0f}, SmoothStep(0.3f, 0.9f, -body.y)));
  // Level on the water, behind the swimmer, whose shoulders turn with the arms.
  const float floats = torso.floats;
  const Vector3 astern = Vector3Normalize(
      Vector3Lerp(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, side),
                  Vector3Normalize({body.x, 0.0f, body.z}),
                  SmoothStep(0.3f, 0.6f, std::hypot(body.x, body.z))));
  const Vector3 down = Vector3Normalize(Vector3Lerp(hangs, astern, floats));

  const bool slung = torso.slung[0] || torso.slung[1];
  const float back = std::max(
      Vector3DotProduct(air, rear) - kBillows * Vector3DotProduct(air, down),
      0.0f);
  const float gale = 1.0f - std::exp(-back / kLifts);
  const float give = (1.0f - 0.3f * stiffness_) * (slung ? 0.6f : 1.0f);
  // A dash is over before the springs of a run would lift the cloth.
  const float storm = SmoothStep(kStorm.x, kStorm.y, back);
  const float hanging = std::lerp(kHanging, kBuoyant, torso.treads);
  lift_.Follow(std::lerp(hanging + kLifted * give * gale, kStraight, storm),
               std::lerp(7.0f, 26.0f, storm), std::lerp(0.8f, 1.0f, storm),
               seconds);
  trail_.Follow(lift_.at, std::lerp(6.0f, 30.0f, storm),
                std::lerp(0.5f, 1.0f, storm), seconds);
  sway_.Follow(
      std::clamp(kSideways * Vector3DotProduct(air, side) - kLags * turn,
                 -kMostSway, kMostSway),
      5.5f, 0.5f, seconds);
  phase_ = std::fmod(phase_ + (2.2f + 6.0f * gale) * seconds, 2.0f * PI);
  const float ripple = std::lerp(std::lerp(kStillRipple, kDrifts, torso.treads),
                                 kRipple * give, gale);

  points_.resize(kPoints);
  const float step =
      (length_ + kRings.back().high) / static_cast<float>(kDown - kMantle);
  for (int column = 0; column < kAcross; ++column) {
    const float across =
        1.0f - 2.0f * static_cast<float>(column) / (kAcross - 1);
    for (int row = 0; row < kMantle; ++row) {
      points_[row * kAcross + column] = OnShoulders(torso, row, across);
    }
    const Vector3 edge = points_[(kMantle - 1) * kAcross + column];
    Vector3 hung = {};
    for (int row = kMantle; row < kDown; ++row) {
      const float share =
          static_cast<float>(row - kMantle + 1) / (kDown - kMantle);
      const float wave = std::sin(phase_ - 4.5f * share + 1.1f * across);
      const float angle =
          (1.0f - floats) * std::lerp(lift_.at, trail_.at, share) +
          ripple * share * wave;
      hung += Vector3Normalize(down * std::cos(angle) + rear * std::sin(angle) +
                               side * std::sin(sway_.at * share)) *
              step;
      const Vector3 flat =
          torso.neck - down * kRings.back().high +
          side * (across * std::lerp(kShoulders, width_ / 2.0f, share)) +
          rear * (kRings.back().deep + 0.05f * share - 0.07f * across * across);
      Vector3 at =
          Vector3Lerp(edge, flat, SmoothStep(0.0f, 0.45f, share)) + hung;
      at.y = std::lerp(at.y, torso.surface + 0.04f + 0.03f * wave,
                       floats * SmoothStep(0.0f, 0.4f, share));
      if (torso.mount) {
        const Vector3 last = points_[(row - 1) * kAcross + column];
        const Vector3 over = OverMount(*torso.mount, last, at, rear);
        hung += over - at;
        at = over;
      }
      points_[row * kAcross + column] = at;
    }
  }

  std::array<float, kPoints> pushed{};
  for (int i = kAcross; i < kPoints; ++i) {
    pushed[i] = behind.Push(points_[i], i < kCarried ? 0.0f : kLoose);
  }
  const float kept = std::exp(-kRoomDrops * seconds);
  for (int i = kAcross; i < kPoints; ++i) {
    const int column = i % kAcross;
    const float beside =
        std::max({column > 0 ? pushed[i - 1] : 0.0f,
                  column < kAcross - 1 ? pushed[i + 1] : 0.0f,
                  i + kAcross < kPoints ? pushed[i + kAcross] : 0.0f,
                  pushed[i - kAcross]});
    room_[i] = std::max({room_[i] * kept, pushed[i], kSpread * beside});
    Vector3& at = points_[i];
    at += rear * room_[i];
    at -= rear * behind.Pull(at, Vector3DotProduct(torso.neck - at, down));
    at.y = std::max(at.y, torso.floor + 0.02f);
  }
}

namespace {

// Held out by the hem, for the picture.
std::vector<Vector3> Spread(std::vector<Vector3> points) {
  const float half = std::abs(points.back().x);
  for (std::size_t i = 0; i < points.size(); ++i) {
    const std::size_t row = i / Cloth::kAcross;
    const float down =
        static_cast<float>(row) / static_cast<float>(Cloth::kDown - 1);
    const float out = points[i].x / half;
    points[i].x *= std::lerp(0.66f, 1.6f, std::pow(down, 0.8f));
    points[i].y += 0.3f * half * down * out * out;
  }
  return points;
}

}  // namespace

Cloaks::Cloaks(const ItemTable& items) {
  for (const auto& [id, item] : items.by_id) {
    if (item.look().has_cloak()) {
      looks_[id] = item.look();
      emblems_[id] = SewnOn(item.look().cloak());
      Cloth cloth(item.look().cloak());
      const Torso torso{
          {0.16f, 1.42f, 0}, {-0.16f, 1.42f, 0}, {0, 1.48f, 0}, {}};
      cloth.Update(torso, {}, 0.0f, 0.0f);
      pictures_[id] = ClothMesh(emblems_[id], item.look().cloak());
      Fill(*pictures_[id], Spread(cloth.points()), torso, item.look().cloak(),
           ColorsOf(item.look().cloak(),
                    item.look().dyed() ? WHITE : GetColor(item.look().tint())),
           emblems_[id]);
      Send(*pictures_[id]);
    }
  }
}

void Cloaks::Update(const std::vector<Figure>& figures,
                    const Characters& characters,
                    const std::map<uint64_t, Limb>& mounts,
                    const Camera3D& camera, Vector3 wind, float seconds) {
  const Vector3 ahead = Vector3Normalize(camera.target - camera.position);
  std::map<uint64_t, Worn> worn;
  std::vector<const Figure*> seen;
  for (const Figure& figure : figures) {
    const auto item = std::ranges::find_if(
        figure.wearing, [this](uint32_t id) { return looks_.contains(id); });
    if (item == figure.wearing.end()) {
      continue;
    }
    auto was = worn_.find(Who(figure));
    if (was == worn_.end() || was->second.item != *item) {
      was = worn_
                .insert_or_assign(
                    Who(figure),
                    Worn{*item, Cloth(looks_[*item].cloak()),
                         ClothMesh(emblems_[*item], looks_[*item].cloak())})
                .first;
    }
    const Vector3 away = figure.position - camera.position;
    const float distance = Vector3Length(away);
    was->second.waited += seconds;
    if (distance < kClose / 2 || was->second.cloth.points().empty() ||
        (distance < kSeen && Vector3DotProduct(away, ahead) > distance / 2)) {
      seen.push_back(&figure);
    }
    worn.insert(worn_.extract(was));
  }
  struct Moving {
    Worn* cloak;
    const items::Look* look;
    Torso torso;
    Color color;
    Vector3 air;
    float turn;
  };
  std::vector<Moving> moving;
  for (const Figure* figure : seen) {
    Worn& cloak = worn.at(Who(*figure));
    const float passed = std::max(cloak.waited, 0.001f);
    Vector3 moved = DrawnAt(*figure) - cloak.position;
    float turned = std::remainder(DrawnYaw(*figure) - cloak.yaw, 2.0f * PI);
    if (Vector3Length(moved) > std::max(kJump, kLeap * passed)) {
      cloak.cloth.Drop();
      moved = {};
      turned = 0.0f;
    }
    cloak.position = DrawnAt(*figure);
    cloak.yaw = DrawnYaw(*figure);
    Torso torso = characters.TorsoOf(*figure);
    float dry = 1.0f;
    if (const auto mount = mounts.find(Who(*figure)); mount != mounts.end()) {
      torso.mount = mount->second;
    }
    if (figure->swim != Swim::kNone) {
      // Meters of a dive that pull it under.
      constexpr float kPulled = 0.4f;
      torso.surface = figure->position.y + figure->depth;
      const float share = StrokeOf(*figure).share;
      torso.floats = figure->afloat * share *
                     std::clamp(1.0f + figure->elevation / kPulled, 0.0f, 1.0f);
      torso.treads = figure->afloat * (1.0f - share);
      dry = 1.0f - figure->afloat;
    }
    const items::Look& look = looks_.at(cloak.item);
    moving.push_back(
        {.cloak = &cloak,
         .look = &look,
         .torso = std::move(torso),
         .color = look.dyed() ? figure->color : GetColor(look.tint()),
         .air = wind * dry - moved / passed,
         .turn = turned / passed});
  }
  const auto move = [&](int i) {
    Moving& one = moving[i];
    Worn& cloak = *one.cloak;
    cloak.cloth.Update(one.torso, one.air, one.turn,
                       std::exchange(cloak.waited, 0.0f));
    Fill(*cloak.mesh, cloak.cloth.points(), one.torso, one.look->cloak(),
         ColorsOf(one.look->cloak(), one.color), emblems_.at(cloak.item));
  };
  // A few are done before the other cores have started.
  if (moving.size() > kAlone) {
    Spread(static_cast<int>(moving.size()), move);
  } else {
    for (int i = 0; i < static_cast<int>(moving.size()); ++i) {
      move(i);
    }
  }
  for (const Moving& one : moving) {
    Send(*one.cloak->mesh);
  }
  for (auto& [who, cloak] : worn_) {
    cloak.left += seconds;
    if (cloak.left < Animator::kCrumble) {
      worn.emplace(who, cloak);
    }
  }
  worn_ = std::move(worn);
}

void Cloaks::Draw(const Figure& figure, Color color, Instances& into) const {
  const auto worn = worn_.find(Who(figure));
  for (const uint32_t item : figure.wearing) {
    const auto look = looks_.find(item);
    if (look == looks_.end()) {
      continue;
    }
    if (!figure.body) {
      into.Add(*pictures_.at(item), MatrixIdentity(),
               {.color = look->second.dyed() ? color : WHITE,
                .dissolve = figure.dissolve,
                .rimmed = kRimmed});
    } else if (worn != worn_.end() && worn->second.item == item) {
      const Worn& cloak = worn->second;
      const Vector3 from = Vector3Negate(cloak.position);
      const Vector3 to = DrawnAt(figure);
      into.Add(*cloak.mesh,
               MatrixTranslate(from.x, from.y, from.z) *
                   MatrixRotateY(DrawnYaw(figure) - cloak.yaw) *
                   MatrixTranslate(to.x, to.y, to.z),
               {.emission = -figure.struck,
                .dissolve = figure.dissolve,
                .rimmed = kRimmed,
                .wet = figure.wet,
                .waterline = figure.position.y + figure.soaked,
                .charred = figure.charred,
                .wear = 1.0f,
                .water = figure.water});
    }
  }
}

}  // namespace nanommo
