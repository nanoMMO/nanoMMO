#include "client/figures/cloaks.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

constexpr int kAcross = Cloth::kAcross;
constexpr int kDown = Cloth::kDown;
constexpr int kPoints = kAcross * kDown;

constexpr int kSteps = 3;
constexpr int kPasses = 6;
constexpr float kGravity = 9.8f;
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

}

Cloth::Cloth(const items::Cloak& cloak)
    : speeds_(kPoints), drag_(std::lerp(2.6f, 1.4f, cloak.stiffness())) {
  const auto link = [this](int a, int b, float pull = 1.0f) {
    links_.push_back({a, b, Vector3Distance(shape_[a], shape_[b]), pull});
  };
  for (int i = 0; i < kPoints; ++i) {
    const int column = i % kAcross;
    const float across = 1.0f - 2.0f * column / (kAcross - 1);
    const float down = static_cast<float>(i / kAcross) / (kDown - 1);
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

void Cloth::Update(const Torso& torso, Vector3 wind, float seconds) {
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
  const float step = std::min(seconds, 0.05f) / kSteps;
  for (int n = 0; n < kSteps && step > 0.0f; ++n) {
    const std::vector<Vector3> before = points_;
    for (int i = 0; i < kPoints; ++i) {
      if (i < kAcross) {
        points_[i] = Vector3Lerp(points_[i], hung(i), 1.0f / (kSteps - n));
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
    }
  }
}

Cloaks::~Cloaks() { MemFree(material_.maps); }

void Cloaks::Update(const std::vector<Figure>& figures,
                    const Characters& characters, Vector3 wind, float seconds) {
  std::map<uint64_t, Worn> worn;
  for (const Figure& figure : figures) {
    const auto item = std::ranges::find_if(
        figure.wearing, [this](uint32_t id) { return looks_.contains(id); });
    if (item == figure.wearing.end()) {
      continue;
    }
    auto was = worn_.find(Who(figure));
    if (was == worn_.end() || was->second.item != *item) {
      const std::shared_ptr<Mesh> mesh(
          new Mesh(GenMeshPlane(1.0f, 1.0f, kAcross - 1, kDown - 1)),
          [](Mesh* old) {
            UnloadMesh(*old);
            delete old;
          });
      was =
          worn_
              .insert_or_assign(Who(figure),
                                Worn{*item, Cloth(looks_[*item].cloak()), mesh})
              .first;
    }
    Worn& cloak = was->second;
    cloak.position = figure.position;
    cloak.yaw = figure.yaw;
    cloak.cloth.Update(characters.TorsoOf(figure), wind, seconds);
    Fill(*cloak.mesh, cloak.cloth.points());
    worn.insert(worn_.extract(was));
  }
  worn_ = std::move(worn);
}

void Cloaks::Draw(const Figure& figure, Color color) const {
  const auto worn = worn_.find(Who(figure));
  if (worn == worn_.end() ||
      std::ranges::find(figure.wearing, worn->second.item) ==
          figure.wearing.end()) {
    return;
  }
  const Worn& cloak = worn->second;
  const items::Look& look = looks_.at(cloak.item);
  material_.maps[MATERIAL_MAP_DIFFUSE].color =
      look.dyed() ? color : GetColor(look.tint());
  const Matrix moved =
      MatrixTranslate(-cloak.position.x, -cloak.position.y, -cloak.position.z) *
      MatrixRotateY(figure.yaw - cloak.yaw) *
      MatrixTranslate(figure.position.x, figure.position.y, figure.position.z);
  rlDisableBackfaceCulling();
  DrawMesh(*cloak.mesh, material_, moved);
  rlEnableBackfaceCulling();
}

}
