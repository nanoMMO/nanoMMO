#include "client/figures/cloaks.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

constexpr int kAcross = Cloth::kAcross;
constexpr int kDown = Cloth::kDown;
constexpr int kPoints = kAcross * kDown;

constexpr int kPasses = 6;
constexpr float kGravity = 9.8f;
constexpr float kClose = 18.0f;
constexpr float kSeen = 60.0f;
constexpr float kJump = 1.0f;
constexpr float kShoulders = 0.18f;
constexpr float kFold = 0.015f;

void Fill(const Mesh& mesh, const std::vector<Vector3>& points) {
  std::vector<Vector3> normals;
  for (int i = 0; i < kPoints; ++i) {
    const int column = i % kAcross;
    const Vector3 across = points[column < kAcross - 1 ? i + 1 : i] -
                           points[column > 0 ? i - 1 : i];
    const Vector3 down =
        points[std::min(i + kAcross, kPoints - kAcross + column)] -
        points[std::max(i - kAcross, column)];
    normals.push_back(Vector3Normalize(Vector3CrossProduct(down, across)));
  }
  const int size = kPoints * sizeof(Vector3);
  UpdateMeshBuffer(mesh, 0, points.data(), size, 0);
  UpdateMeshBuffer(mesh, 2, normals.data(), size, 0);
}

std::shared_ptr<Mesh> ClothMesh() {
  return {new Mesh(GenMeshPlane(1.0f, 1.0f, kAcross - 1, kDown - 1)),
          [](Mesh* old) {
            UnloadMesh(*old);
            delete old;
          }};
}

void KeepOut(Vector3& point, const Limb& limb) {
  const Vector3 along = limb.to - limb.from;
  const float share = Vector3DotProduct(point - limb.from, along) /
                      Vector3DotProduct(along, along);
  const Vector3 middle = limb.from + along * std::clamp(share, 0.0f, 1.0f);
  const Vector3 out = point - middle;
  const float distance = std::max(Vector3Length(out), 0.001f);
  if (distance < limb.radius) {
    point = middle + out * (limb.radius / distance);
  }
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
    const float down = static_cast<float>(row) / (kDown - 1);
    const float half = std::lerp(kShoulders, cloak.width() / 2.0f, down);
    shape_.push_back({half * across,
                      -0.03f - 0.04f * across * across - cloak.length() * down,
                      0.12f - 0.03f * across * across + 0.05f * down +
                          kFold * (1.0f + std::sin(column * PI / 2.0f))});
    if (i < kAcross) {
      continue;
    }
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

void Cloth::Update(const Torso& torso, Vector3 wind, float seconds, int steps) {
  clock_ += seconds;
  const Vector3 left = Vector3Normalize(torso.left - torso.right);
  const Vector3 up = Vector3Normalize(torso.neck - torso.hips);
  const Vector3 back = Vector3CrossProduct(up, left);
  const auto hung = [&](int i) {
    const Vector3& at = shape_[i];
    return torso.neck + left * at.x + up * at.y + back * at.z;
  };
  for (int i = static_cast<int>(points_.size()); i < kPoints; ++i) {
    points_.push_back(hung(i));
  }
  const float step = std::min(seconds, 0.05f) / steps;
  for (int n = 0; n < steps && step > 0.0f; ++n) {
    const std::vector<Vector3> before = points_;
    for (int i = 0; i < kPoints; ++i) {
      if (i < kAcross) {
        points_[i] = Vector3Lerp(points_[i], hung(i), 1.0f / (steps - n));
        continue;
      }
      const float gust = 0.7f + 0.3f * std::sin(3.0f * clock_ + 0.4f * i);
      speeds_[i] += (wind * gust - speeds_[i]) * (drag_ * step);
      speeds_[i].y -= kGravity * step;
      points_[i] += speeds_[i] * step;
    }
    for (int pass = 0; pass < kPasses; ++pass) {
      for (const Link& link : links_) {
        const Vector3 gap = points_[link.b] - points_[link.a];
        const float length = std::max(Vector3Length(gap), 0.001f);
        const Vector3 pull = gap * (link.pull * (1.0f - link.length / length));
        const bool pinned = link.b < kAcross;
        points_[link.a] += pull * (pinned ? 1.0f : 0.5f);
        points_[link.b] -= pull * (pinned ? 0.0f : 0.5f);
      }
    }
    for (int i = kAcross; i < kPoints; ++i) {
      for (const Limb& limb : torso.limbs) {
        KeepOut(points_[i], limb);
      }
      points_[i].y = std::max(points_[i].y, torso.floor + 0.02f);
      speeds_[i] = (points_[i] - before[i]) / step;
    }
  }
}

Cloaks::Cloaks(const ItemTable& items, Shader shader)
    : material_(LoadMaterialDefault()) {
  material_.shader = shader;
  for (const auto& [id, item] : items.by_id) {
    if (item.look().has_cloak()) {
      looks_[id] = item.look();
      Cloth cloth(item.look().cloak());
      cloth.Update({{0.16f, 1.42f, 0}, {-0.16f, 1.42f, 0}, {0, 1.48f, 0}, {}},
                   {}, 0.0f);
      pictures_[id] = ClothMesh();
      Fill(*pictures_[id], cloth.points());
    }
  }
}

Cloaks::~Cloaks() { MemFree(material_.maps); }

void Cloaks::Update(const std::vector<Figure>& figures,
                    const Characters& characters, const Camera3D& camera,
                    Vector3 wind, float seconds) {
  const Vector3 ahead = Vector3Normalize(camera.target - camera.position);
  std::map<uint64_t, Worn> worn;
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
    Worn& cloak = was->second;
    const Vector3 away = figure.position - camera.position;
    const float distance = Vector3Length(away);
    const bool seen =
        distance < kClose / 2 ||
        (distance < kSeen && Vector3DotProduct(away, ahead) > distance / 2);
    if (seen || cloak.cloth.points().empty()) {
      if (Vector3Distance(figure.position, cloak.position) > kJump) {
        cloak.cloth.Drop();
      }
      cloak.position = figure.position;
      cloak.yaw = figure.yaw;
      cloak.cloth.Update(characters.TorsoOf(figure), wind, seconds,
                         distance < kClose ? 3 : 1);
      Fill(*cloak.mesh, cloak.cloth.points());
    }
    worn.insert(worn_.extract(was));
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
        look->second.dyed() ? color : GetColor(look->second.tint());
    rlDisableBackfaceCulling();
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
    rlEnableBackfaceCulling();
  }
}

}  // namespace nanommo
