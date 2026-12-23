#include "client/figures/cloaks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/scene.h"
#include "client/render/spread.h"

namespace nanommo {

namespace {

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
constexpr int kPoints = kAcross * kDown;
constexpr int kCarried = Cloth::kMantle * kAcross;

constexpr int kSteps = 3;
constexpr int kPasses = 6;

// How many of the nearest cloaks move in each frame, and in each second one.
// The rest take turns over three, and go along with their figure in between.
constexpr int kFine = 14;
constexpr int kOften = 34;
constexpr std::size_t kAlone = 6;
constexpr float kGravity = 9.8f;
constexpr float kClose = 18.0f;
constexpr float kSeen = 60.0f;
constexpr float kJump = 1.0f;
constexpr float kFlutter = 1.6f;
// The share of its speed that cloth keeps in a step where it touches a body.
constexpr float kRub = 0.35f;
constexpr float kAlong = 0.7f;
// In meters a second.
constexpr float kFastest = 12.0f;
// In meters, how far behind the neck the cloth stays, and off the limbs.
constexpr float kBehind = 0.04f;
constexpr float kLoose = 0.025f;
constexpr float kSpread = 0.6f;
// In meters, how far under a weapon the cloth lies and how far to its sides,
// from where it swells out this much a meter.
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

struct Colors {
  Color cloth;
  Color lining;
  Color trim;
};

Colors ColorsOf(const items::Cloak& cloak, Color cloth) {
  return {cloth,
          cloak.lining() != 0 ? GetColor(cloak.lining())
                              : ColorBrightness(cloth, -0.4f),
          cloak.trim() != 0 ? GetColor(cloak.trim()) : cloth};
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

bool KeepOut(Vector3& point, const Limb& limb) {
  const Vector3 along = limb.to - limb.from;
  const float share = Vector3DotProduct(point - limb.from, along) /
                      Vector3DotProduct(along, along);
  const Vector3 middle = limb.from + along * std::clamp(share, 0.0f, 1.0f);
  const Vector3 out = point - middle;
  const float distance = std::max(Vector3Length(out), 0.001f);
  if (distance >= limb.radius) {
    return false;
  }
  point = middle + out * (limb.radius / distance);
  return true;
}

// A figure's limbs as seen from behind, for how far back they reach. Pushed out
// of a limb's nearest side, a fast arm would leave the cloth in front of it.
class Back {
 public:
  explicit Back(const Torso& torso);

  /// Nearly level when the figure leans, since the cloth hangs down.
  Vector3 rear() const { return rear_; }

  /// In meters, how far back a point has to go to be `loose` off the limbs.
  float Push(Vector3 point, float loose) const;

  /// In meters, how far in a point has to go to be under what's slung over it.
  /// Beside that it stays off the limbs, which an elbow in a run needs. On a
  /// mount there's no room below, and the cloth that hangs lower in still air,
  /// by its height over the neck, streams out from under it.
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

void Fill(const Mesh& mesh, const std::vector<Vector3>& points,
          const Torso& torso, bool close, const items::Cloak& cloak,
          const Colors& colors) {
  auto* at = reinterpret_cast<Vector3*>(mesh.vertices);
  auto* out = reinterpret_cast<Vector3*>(mesh.normals);
  auto* color = reinterpret_cast<Color*>(mesh.colors);
  const float side = kTrim / cloak.width();
  const float hem = kTrim / cloak.length();
  const float mantle = static_cast<float>(Cloth::kMantle - 1) / (kDown - 1);
  const float folds = std::round(cloak.width() / kFoldWide);
  std::array<float, kColumns> across;
  std::array<float, kColumns> waves;
  for (int column = 0; column < kColumns; ++column) {
    across[column] = Line(column, kColumns, side, true);
    // Folds of one width all the way across would look ruled.
    const float off = across[column] - 0.5f;
    waves[column] =
        0.5f + 0.5f * std::cos(2.0f * PI *
                               (folds * off + 0.22f * std::sin(9.0f * off)));
  }
  std::array<float, kRows> down;
  for (int row = 0; row < kRows; ++row) {
    down[row] = Line(row, kRows, hem, false);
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
  if (close) {
    std::array<float, kFace> pushed{};
    for (int i = kColumns; i < kFace; ++i) {
      const bool carried = down[i / kColumns] <= mantle;
      pushed[i] = back.Push(at[i], carried ? 0.0f : kLoose);
    }
    // The cloth round an elbow goes along, or its corners would cut through it.
    for (int i = kColumns; i < kFace; ++i) {
      const int column = i % kColumns;
      const float most = std::max(
          {pushed[column > 0 ? i - 1 : i],
           pushed[column < kColumns - 1 ? i + 1 : i], pushed[i - kColumns],
           pushed[i + kColumns < kFace ? i + kColumns : i]});
      at[i] += back.rear() * std::max(kSpread * most, pushed[i]);
    }
  }
  const std::vector<Vector3> flat = NormalsOf(at);
  std::array<float, kFace> lit;
  for (int i = 0; i < kFace; ++i) {
    const float wave = waves[i % kColumns];
    const float deep = std::sqrt(std::clamp(
        (down[i / kColumns] - mantle) / (1.0f - mantle), 0.0f, 1.0f));
    at[i] = at[i] + flat[i] * (kFoldDeep * deep * wave);
    const float hangs = std::lerp(
        kRings.back().high, -cloak.length(),
        std::max(down[i / kColumns] - mantle, 0.0f) / (1.0f - mantle));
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
}

void Send(const Mesh& mesh) {
  UpdateMeshBuffer(mesh, 0, mesh.vertices, 2 * kFace * sizeof(Vector3), 0);
  UpdateMeshBuffer(mesh, 2, mesh.normals, 2 * kFace * sizeof(Vector3), 0);
  UpdateMeshBuffer(mesh, 3, mesh.colors, 2 * kFace * sizeof(Color), 0);
}

std::shared_ptr<Mesh> ClothMesh() {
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
  auto mesh = std::make_unique<Mesh>();
  mesh->vertexCount = 2 * kFace;
  mesh->triangleCount = static_cast<int>(corners.size() / 3);
  mesh->vertices = static_cast<float*>(MemAlloc(2 * kFace * sizeof(Vector3)));
  mesh->normals = static_cast<float*>(MemAlloc(2 * kFace * sizeof(Vector3)));
  mesh->colors =
      static_cast<unsigned char*>(MemAlloc(2 * kFace * sizeof(Color)));
  mesh->indices = static_cast<uint16_t*>(
      MemAlloc(static_cast<unsigned int>(corners.size() * sizeof(uint16_t))));
  std::ranges::copy(corners, mesh->indices);
  // 1 at one corner of each triangle, which the view for nerds draws its wires
  // by, and a 2 that tells world.vert they're there. The two faces are wound
  // opposite ways.
  mesh->tangents = static_cast<float*>(MemAlloc(2 * kFace * sizeof(Vector4)));
  for (int i = 0; i < kFace; ++i) {
    const int row = i / kColumns;
    const int column = i % kColumns;
    const int front = (row + column) % 3;
    const int back = ((row - column) % 3 + 3) % 3;
    for (const auto& [at, nth] : {std::pair(i, front), {kFace + i, back}}) {
      mesh->tangents[4 * at] = nth == 0 ? 1.0f : 0.0f;
      mesh->tangents[4 * at + 1] = nth == 1 ? 1.0f : 0.0f;
      mesh->tangents[4 * at + 2] = nth == 2 ? 1.0f : 0.0f;
      mesh->tangents[4 * at + 3] = 2.0f;
    }
  }
  UploadMesh(mesh.get(), true);
  return {mesh.release(), [](Mesh* old) {
            UnloadMesh(*old);
            delete old;
          }};
}

}  // namespace

Cloth::Cloth(const items::Cloak& cloak)
    : speeds_(kPoints), drag_(std::lerp(2.6f, 1.4f, cloak.stiffness())) {
  const auto link = [this](int a, int b, float pull = 1.0f) {
    links_.push_back({a, b, Vector3Distance(shape_[a], shape_[b]), pull});
  };
  for (int i = 0; i < kPoints; ++i) {
    const int column = i % kAcross;
    const float across = 1.0f - 2.0f * column / (kAcross - 1);
    const int row = i / kAcross;
    if (row < kMantle) {
      const Ring& ring = kRings[row];
      const float turn = across * ring.turn;
      const float side = std::sin(turn);
      shape_.push_back({ring.wide * side, ring.high + ring.rise * side * side,
                        ring.deep * std::cos(turn)});
      continue;
    }
    const float down =
        static_cast<float>(row - kMantle + 1) / (kDown - kMantle);
    const float half = std::lerp(0.26f, cloak.width() / 2.0f, down);
    shape_.push_back(
        {half * across, std::lerp(kRings.back().high, -cloak.length(), down),
         kRings.back().deep + 0.05f * down - 0.07f * across * across});
    link(i, i - kAcross);
    if (column > 0) {
      link(i, i - 1);
      link(i, i - kAcross - 1);
      link(i - 1, i - kAcross);
    }
    if (column > 1) {
      link(i, i - 2, 0.5f * cloak.stiffness());
    }
    if (i >= 2 * kAcross) {
      link(i, i - 2 * kAcross, 0.5f * cloak.stiffness());
    }
  }
}

void Cloth::Drop() {
  points_.clear();
  speeds_.assign(kPoints, Vector3Zero());
}

void Cloth::Update(const Torso& torso, Vector3 wind, float seconds, bool fine) {
  const int steps = fine ? kSteps : 1;
  const int passes = fine ? kPasses : kPasses / 2;
  clock_ += seconds;
  const Vector3 left = Vector3Normalize(torso.left - torso.right);
  const Vector3 up = Vector3Normalize(torso.neck - torso.hips);
  const Vector3 back = Vector3CrossProduct(up, left);
  const Back behind(torso);
  const Vector3 rear = behind.rear();
  // The mantle fits the shoulders, which are wider and thicker on some builds.
  const float half = Vector3Distance(torso.left, torso.right) / 2.0f;
  const float joint = Vector3DotProduct(torso.left - torso.neck, up);
  const auto hung = [&](int i) {
    Vector3 at = shape_[i];
    if (i >= kAcross && i < kCarried) {
      const Ring& ring = kRings[i / kAcross];
      const bool edge = i >= 2 * kAcross;
      const float side = at.x / ring.wide;
      const float top =
          joint + torso.shoulder * (edge ? 0.6f : 1.0f) + (edge ? 0.0f : 0.05f);
      at.x = side * (half + (edge ? torso.shoulder + 0.005f : 0.0f));
      at.y += (top - ring.high - ring.rise) * side * side;
    }
    return torso.neck + left * at.x + up * at.y + back * at.z;
  };
  for (int i = static_cast<int>(points_.size()); i < kPoints; ++i) {
    points_.push_back(hung(i));
    rear_ = rear;
  }
  // A spin takes most of the cloth along, which would wrap round the body.
  const float turn = kAlong * std::remainder(std::atan2(rear.x, rear.z) -
                                                 std::atan2(rear_.x, rear_.z),
                                             2.0f * PI);
  for (int i = kCarried; i < kPoints; ++i) {
    points_[i] = torso.neck + Vector3RotateByAxisAngle(points_[i] - torso.neck,
                                                       {0, 1, 0}, turn);
    speeds_[i] = Vector3RotateByAxisAngle(speeds_[i], {0, 1, 0}, turn);
  }
  rear_ = rear;
  const float step = std::min(seconds, 0.05f) / steps;
  for (int n = 0; n < steps && step > 0.0f; ++n) {
    const std::vector<Vector3> before = points_;
    for (int i = 0; i < kPoints; ++i) {
      if (i < kCarried) {
        points_[i] = Vector3Lerp(points_[i], hung(i), 1.0f / (steps - n));
        continue;
      }
      const float gust = 0.7f + 0.3f * std::sin(3.0f * clock_ + 0.4f * i);
      const Vector3 air = wind * gust - speeds_[i];
      const float down = static_cast<float>(i / kAcross) / (kDown - 1);
      const float ripple =
          std::sin(11.0f * clock_ - 7.0f * down + 0.5f * (i % kAcross));
      speeds_[i] +=
          air * (drag_ * step) +
          back * (kFlutter * down * Vector3Length(air) * ripple * step);
      speeds_[i].y -= kGravity * step;
      points_[i] += speeds_[i] * step;
    }
    for (int pass = 0; pass < passes; ++pass) {
      for (const Link& link : links_) {
        const Vector3 gap = points_[link.b] - points_[link.a];
        const float length = std::max(Vector3Length(gap), 0.001f);
        const Vector3 pull = gap * (link.pull * (1.0f - link.length / length));
        const bool pinned = link.b < kCarried;
        points_[link.a] += pull * (pinned ? 1.0f : 0.5f);
        points_[link.b] -= pull * (pinned ? 0.0f : 0.5f);
      }
    }
    for (int i = kAcross; i < kPoints; ++i) {
      bool rubs = false;
      if (i >= kCarried) {
        const float ahead =
            Vector3DotProduct(torso.neck - points_[i], rear) + kBehind;
        points_[i] += rear * std::max(ahead, 0.0f);
        rubs = torso.mount && KeepOut(points_[i], *torso.mount);
      }
      const float push = behind.Push(points_[i], i < kCarried ? 0.0f : kLoose);
      points_[i] += rear * push;
      const float pull = behind.Pull(points_[i], shape_[i].y);
      points_[i] -= rear * pull;
      rubs = rubs || push > 0.0f || pull > 0.0f;
      points_[i].y = std::max(points_[i].y, torso.floor + 0.02f);
      speeds_[i] = Vector3ClampValue(
          (points_[i] - before[i]) * ((rubs ? kRub : 1.0f) / step), 0.0f,
          kFastest);
    }
  }
}

namespace {

// Held out by its hem, for its picture.
std::vector<Vector3> Spread(std::vector<Vector3> points) {
  const float half = std::abs(points.back().x);
  for (std::size_t i = 0; i < points.size(); ++i) {
    const float down = static_cast<float>(i / Cloth::kAcross) /
                       static_cast<float>(Cloth::kDown - 1);
    const float out = points[i].x / half;
    points[i].x *= std::lerp(0.66f, 1.6f, std::pow(down, 0.8f));
    points[i].y += 0.3f * half * down * out * out;
  }
  return points;
}

}  // namespace

Cloaks::Cloaks(const ItemTable& items, Shader shader)
    : material_(LoadMaterialDefault()) {
  material_.shader = shader;
  for (const auto& [id, item] : items.by_id) {
    if (item.look().has_cloak()) {
      looks_[id] = item.look();
      Cloth cloth(item.look().cloak());
      const Torso torso{
          {0.16f, 1.42f, 0}, {-0.16f, 1.42f, 0}, {0, 1.48f, 0}, {}};
      cloth.Update(torso, {}, 0.0f);
      pictures_[id] = ClothMesh();
      Fill(*pictures_[id], Spread(cloth.points()), torso, true,
           item.look().cloak(),
           ColorsOf(item.look().cloak(),
                    item.look().dyed() ? WHITE : GetColor(item.look().tint())));
      Send(*pictures_[id]);
    }
  }
}

Cloaks::~Cloaks() { MemFree(material_.maps); }

void Cloaks::Update(const std::vector<Figure>& figures,
                    const Characters& characters,
                    const std::map<uint64_t, Limb>& mounts,
                    const Camera3D& camera, Vector3 wind, float seconds) {
  const Vector3 ahead = Vector3Normalize(camera.target - camera.position);
  ++frame_;
  std::map<uint64_t, Worn> worn;
  struct Seen {
    float distance;
    const Figure* figure;
  };
  std::vector<Seen> seen;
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
                    Worn{*item, Cloth(looks_[*item].cloak()), ClothMesh()})
                .first;
    }
    const Vector3 away = figure.position - camera.position;
    const float distance = Vector3Length(away);
    was->second.waited += seconds;
    if (distance < kClose / 2 || was->second.cloth.points().empty() ||
        (distance < kSeen && Vector3DotProduct(away, ahead) > distance / 2)) {
      seen.push_back({distance, &figure});
    }
    worn.insert(worn_.extract(was));
  }
  std::ranges::sort(seen, {}, &Seen::distance);
  struct Moving {
    Worn* cloak;
    const items::Look* look;
    Torso torso;
    Color color;
    bool fine;
  };
  std::vector<Moving> moving;
  for (int i = 0; i < static_cast<int>(seen.size()); ++i) {
    const auto& [distance, figure] = seen[i];
    Worn& cloak = worn.at(Who(*figure));
    const int turns = i < kFine ? 1 : i < kOften ? 2 : 3;
    if (!cloak.cloth.points().empty() &&
        (frame_ + static_cast<int>(figure->id)) % turns != 0) {
      continue;
    }
    if (Vector3Distance(figure->position, cloak.position) > kJump * turns) {
      cloak.cloth.Drop();
    }
    cloak.position = figure->position;
    cloak.yaw = figure->yaw;
    Torso torso = characters.TorsoOf(*figure);
    if (const auto mount = mounts.find(Who(*figure)); mount != mounts.end()) {
      torso.mount = mount->second;
    }
    const items::Look& look = looks_.at(cloak.item);
    moving.push_back(
        {.cloak = &cloak,
         .look = &look,
         .torso = std::move(torso),
         .color = look.dyed() ? ColorOf(*figure) : GetColor(look.tint()),
         .fine = i < kFine && distance < kClose});
  }
  const auto move = [&](int i) {
    Moving& one = moving[i];
    Worn& cloak = *one.cloak;
    cloak.cloth.Update(one.torso, wind, std::exchange(cloak.waited, 0.0f),
                       one.fine);
    Fill(*cloak.mesh, cloak.cloth.points(), one.torso, one.fine,
         one.look->cloak(), ColorsOf(one.look->cloak(), one.color));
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

void Cloaks::Draw(const Figure& figure, Color color) const {
  const auto worn = worn_.find(Who(figure));
  for (const uint32_t item : figure.wearing) {
    const auto look = looks_.find(item);
    if (look == looks_.end()) {
      continue;
    }
    material_.maps[MATERIAL_MAP_DIFFUSE].color =
        !figure.body && look->second.dyed() ? color : WHITE;
    if (!figure.body) {
      DrawMesh(*pictures_.at(item), material_, MatrixIdentity());
    } else if (worn != worn_.end() && worn->second.item == item) {
      const Worn& cloak = worn->second;
      const Vector3 from = Vector3Negate(cloak.position);
      const Vector3& to = figure.position;
      DrawMesh(*cloak.mesh, material_,
               MatrixTranslate(from.x, from.y, from.z) *
                   MatrixRotateY(figure.yaw - cloak.yaw) *
                   MatrixTranslate(to.x, to.y, to.z));
    }
  }
}

}  // namespace nanommo
