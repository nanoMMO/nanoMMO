#include "client/scenery/automatons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/figures/figures.h"
#include "client/figures/moves.h"
#include "client/figures/rig.h"
#include "client/render/triangles.h"
#include "client/scenery/buildings.h"
#include "client/scenery/shapes.h"
#include "common/content/automatons.h"
#include "common/content/castle.h"
#include "common/content/figures.h"
#include "common/content/rig.h"

namespace nanommo {

namespace {

using automatons::Piece;

Vector3 Of(const figures::Offset& offset) {
  return {offset.x(), offset.y(), offset.z()};
}

double Lasts(const automatons::Automaton& automaton,
             const automatons::Act& act) {
  return LengthOf(automaton, act) / 1000.0;
}

// The rate changes linearly over the act.
double Ran(const automatons::Act& act, double lasts, double since) {
  const double starts = act.has_starts() ? act.starts() : 1.0;
  const double ends = act.has_ends() ? act.ends() : 1.0;
  return since * (starts + 0.5 * (ends - starts) * since / lasts);
}

// Eases out within the first `snap` of a step, a little past it and back.
double Stepped(const automatons::Automaton& automaton, double time) {
  if (automaton.ticks() <= 0.0f) {
    return time;
  }
  const double steps = time * automaton.ticks();
  const double whole = std::floor(steps);
  constexpr double kPast = 1.1;
  const double back = std::min((steps - whole) / automaton.snap(), 1.0) - 1.0;
  const double moved =
      1.0 + (kPast + 1.0) * back * back * back + kPast * back * back;
  return (whole + moved) / automaton.ticks();
}

// Two corners out and two in per tooth.
void AddGear(std::vector<Face>& faces, const Piece& piece, Vector3 from,
             Vector3 to, Color color) {
  const Vector3 along = Vector3Normalize(Vector3Subtract(to, from));
  Vector3 across = Vector3CrossProduct(along, {0.0f, 1.0f, 0.0f});
  if (Vector3Length(across) < 1e-3f) {
    across = {1.0f, 0.0f, 0.0f};
  }
  across = Vector3Normalize(across);
  const Vector3 other = Vector3CrossProduct(along, across);
  const int corners = 4 * static_cast<int>(piece.teeth());
  const auto corner = [&](Vector3 middle, int k) {
    const float turn = 2.0f * PI * static_cast<float>(k % corners) /
                       static_cast<float>(corners);
    const float far = piece.radii(0) * (k % 4 < 2 ? 1.0f : 0.78f);
    return Vector3Add(middle,
                      Vector3Add(Vector3Scale(across, far * std::cos(turn)),
                                 Vector3Scale(other, far * std::sin(turn))));
  };
  const Vector3 middle = Vector3Lerp(from, to, 0.5f);
  for (int k = 0; k < corners; ++k) {
    AddFacing(faces, to, corner(to, k), corner(to, k + 1), from, color);
    AddFacing(faces, from, corner(from, k), corner(from, k + 1), to, color);
    AddFacing(faces, corner(from, k), corner(from, k + 1), corner(to, k + 1),
              middle, color);
    AddFacing(faces, corner(from, k), corner(to, k + 1), corner(to, k), middle,
              color);
  }
}

// ```
//        flat side, toward `up`
//      +-----------+ <- rim
//      |\    |    /|
//       \ \  |  / /      a rib between two lines
//        `--.|.--'
// ```
void AddBowl(std::vector<Face>& faces, const Piece& piece, Vector3 from,
             Vector3 to, Color color) {
  constexpr float kDark = 0.74f;
  const int ribs = piece.sides() > 0 ? static_cast<int>(piece.sides()) : 8;
  const int last = piece.radii_size() - 1;
  const float flatten = piece.flatten() > 0.0f ? piece.flatten() : 1.0f;
  const Vector3 along = Vector3Normalize(Vector3Subtract(to, from));
  const Vector3 across =
      Vector3Normalize(Vector3CrossProduct(along, Of(piece.up())));
  const Vector3 up = Vector3CrossProduct(across, along);
  const auto middle = [&](int ring) {
    return Vector3Lerp(from, to,
                       static_cast<float>(ring) / static_cast<float>(last));
  };
  const auto corner = [&](int ring, int line) {
    const float turn = std::numbers::pi_v<float> * static_cast<float>(line) /
                       static_cast<float>(ribs);
    const float radius = piece.radii(ring);
    return Vector3Add(
        middle(ring),
        Vector3Add(Vector3Scale(across, radius * std::cos(turn)),
                   Vector3Scale(up, -flatten * radius * std::sin(turn))));
  };
  for (int ring = 0; ring < last; ++ring) {
    AddPanel(faces, corner(ring, 0), corner(ring, ribs), corner(ring + 1, ribs),
             corner(ring + 1, 0), up, color);
    for (int rib = 0; rib < ribs; ++rib) {
      const Vector3 a = corner(ring, rib);
      const Vector3 b = corner(ring, rib + 1);
      const Vector3 c = corner(ring + 1, rib + 1);
      const Vector3 d = corner(ring + 1, rib);
      const Vector3 out = Vector3Subtract(
          Vector3Scale(Vector3Add(Vector3Add(a, b), Vector3Add(c, d)), 0.25f),
          Vector3Lerp(middle(ring), middle(ring + 1), 0.5f));
      AddPanel(faces, a, b, c, d, out,
               rib % 2 == 0 ? color : Shade(color, kDark));
    }
  }
  for (const int end : {0, last}) {
    const Vector3 inside = middle(end == 0 ? 1 : last - 1);
    for (int rib = 0; rib < ribs; ++rib) {
      AddFacing(faces, middle(end), corner(end, rib), corner(end, rib + 1),
                inside, color);
    }
  }
}

std::vector<Face> FacesOf(const Piece& piece, uint32_t seed) {
  std::vector<Face> faces;
  const Color color = ColorOf(piece.color());
  const Vector3 from = Of(piece.from());
  const Vector3 to = Of(piece.to());
  const Vector3 along = Vector3Normalize(Vector3Subtract(to, from));
  Vector3 up = {0.0f, 1.0f, 0.0f};
  if (piece.has_up()) {
    up = Vector3Normalize(Of(piece.up()));
  } else if (std::abs(along.y) > 0.9f) {
    up = {0.0f, 0.0f, 1.0f};
  }
  const Vector3 across = Vector3Normalize(Vector3CrossProduct(along, up));
  const auto at = [&](Vector3 middle, float x, float y) {
    return Vector3Add(middle,
                      Vector3Add(Vector3Scale(across, x), Vector3Scale(up, y)));
  };
  const int sides = piece.sides() > 0 ? static_cast<int>(piece.sides()) : 8;
  switch (piece.shape()) {
    case Piece::TURNED: {
      const std::vector<float> radii(piece.radii().begin(),
                                     piece.radii().end());
      AddTurned(faces, from, to, radii, sides, up,
                piece.flatten() > 0.0f ? piece.flatten() : 1.0f, color);
      break;
    }
    case Piece::BALL:
      AddOval(faces, from, Of(piece.size()), sides, color);
      break;
    case Piece::BOX: {
      const float x = 0.5f * piece.size().x();
      const float y = 0.5f * piece.size().y();
      const auto ring = [&](Vector3 middle) {
        return std::vector<Vector3>{at(middle, -x, -y), at(middle, x, -y),
                                    at(middle, x, y), at(middle, -x, y)};
      };
      AddSolid(faces, ring(from), ring(to), color, color);
      break;
    }
    case Piece::GEAR:
      AddGear(faces, piece, from, to, color);
      break;
    case Piece::BOWL:
      AddBowl(faces, piece, from, to, color);
      break;
    case Piece::PLATE: {
      const float half = 0.5f * piece.size().y();
      std::vector<Vector3> low;
      std::vector<Vector3> high;
      for (const figures::Offset& corner : piece.outline()) {
        const Vector3 middle =
            Vector3Add(from, Vector3Scale(along, corner.y()));
        low.push_back(at(middle, corner.x(), -half));
        high.push_back(at(middle, corner.x(), half));
      }
      AddSolid(faces, low, high, color, color);
      break;
    }
    default:
      break;
  }
  for (std::size_t k = 0; k < faces.size(); ++k) {
    const float wear = Roll(seed, static_cast<int>(k) / 2, 3);
    faces[k].color = Shade(faces[k].color, 1.0f - piece.worn() * wear);
  }
  return faces;
}

Mesh MeshOf(const std::vector<Face>& faces, const std::vector<int>& bones) {
  Mesh mesh{};
  mesh.triangleCount = static_cast<int>(faces.size());
  mesh.vertexCount = 3 * mesh.triangleCount;
  const auto count = static_cast<unsigned int>(mesh.vertexCount);
  mesh.vertices = static_cast<float*>(MemAlloc(3 * count * sizeof(float)));
  mesh.normals = static_cast<float*>(MemAlloc(3 * count * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(4 * count));
  mesh.boneIndices = static_cast<unsigned char*>(MemAlloc(4 * count));
  mesh.boneWeights = static_cast<float*>(MemAlloc(4 * count * sizeof(float)));
  std::size_t nth = 0;
  for (std::size_t k = 0; k < faces.size(); ++k) {
    const Face& face = faces[k];
    const Vector3 normal = FaceNormal(face.a, face.b, face.c);
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      std::ranges::copy(std::array{corner.x, corner.y, corner.z},
                        mesh.vertices + 3 * nth);
      std::ranges::copy(std::array{normal.x, normal.y, normal.z},
                        mesh.normals + 3 * nth);
      std::ranges::copy(
          std::array{face.color.r, face.color.g, face.color.b, face.color.a},
          mesh.colors + 4 * nth);
      mesh.boneIndices[4 * nth] = static_cast<unsigned char>(bones[k]);
      mesh.boneWeights[4 * nth] = 1.0f;
      ++nth;
    }
  }
  RoundNormals(&mesh);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace

Cue CueAt(const automatons::Automaton& automaton, double seconds) {
  Cue cue;
  const int acts = automaton.acts_size();
  double round = 0.0;
  for (const automatons::Act& act : automaton.acts()) {
    round += Lasts(automaton, act);
  }
  if (acts == 0 || round <= 0.0) {
    return cue;
  }
  double left = std::max(seconds, 0.0);
  bool first = left < round;
  left = automaton.hourly() ? std::min(left, round) : std::fmod(left, round);
  while (cue.act + 1 < acts &&
         left >= Lasts(automaton, automaton.acts(cue.act))) {
    const automatons::Act& act = automaton.acts(cue.act);
    const double lasts = Lasts(automaton, act);
    left -= lasts;
    cue.wound += Ran(act, lasts, lasts);
    ++cue.act;
    first = false;
  }
  const automatons::Act& act = automaton.acts(cue.act);
  const double lasts = Lasts(automaton, act);
  cue.since = std::min(left, lasts);
  cue.ran = Stepped(automaton, Ran(act, lasts, cue.since));
  cue.wound += cue.ran;
  if (!first && act.blend_ms() > 0) {
    cue.before = (cue.act + acts - 1) % acts;
    const automatons::Act& before = automaton.acts(cue.before);
    const double all = Lasts(automaton, before);
    cue.before_ran = Ran(before, all, all);
    const double t = std::clamp(
        1000.0 * Stepped(automaton, cue.since) / act.blend_ms(), 0.0, 1.0);
    cue.share = static_cast<float>(t * t * (3.0 - 2.0 * t));
  }
  return cue;
}

std::vector<Placed> AutomatonsOf(const castle::Castle& castle) {
  std::vector<Placed> placed;
  for (const CastleFitting& fitting : PlanOf(castle).fittings) {
    if (fitting.kind != castle::Fitting::AUTOMATON) {
      continue;
    }
    Placed& figure = placed.emplace_back();
    figure.building.mutable_automaton()->set_name(fitting.name);
    const Place way = WayOf(fitting.facing);
    figure.frame = {.origin = {fitting.x, fitting.y, fitting.z},
                    .right = {-way.z, 0.0f, way.x},
                    .ahead = {way.x, 0.0f, way.z}};
    figure.index = static_cast<int>(placed.size()) - 1;
  }
  return placed;
}

Automatons::Automatons(const automatons::Automatons& file, const rig::Rig& rig,
                       const std::map<std::string, monsters::Body>& bodies,
                       const std::vector<Placed>& placed) {
  for (const Placed& building : placed) {
    if (!building.building.has_automaton()) {
      continue;
    }
    if (const automatons::Automaton* automaton =
            FindAutomaton(file, building.building.automaton().name())) {
      Add(file, rig, *automaton, building);
      if (const auto body = bodies.find(automaton->body());
          body != bodies.end()) {
        Dress(figures_.back().skeleton, Unfold(body->second.parts()), 1.0f,
              body->second.blend());
      }
    }
  }
}

Automatons::~Automatons() {
  for (Figure& figure : figures_) {
    UnloadModel(figure.skeleton);
    UnloadMesh(figure.mesh);
  }
}

void Automatons::Add(const automatons::Automatons& file, const rig::Rig& rig,
                     const automatons::Automaton& automaton,
                     const Placed& placed) {
  Figure& figure = figures_.emplace_back();
  figure.automaton = automaton;
  figure.scale = automaton.scale() > 0.0f ? automaton.scale() : 1.0f;
  figure.at = placed.frame.At(
      0.0f,
      placed.building.automaton().lift() + figure.scale * automaton.stand(),
      0.0f);
  const Vector3 left = Vector3Scale(placed.frame.right, -figure.scale);
  const Vector3 ahead = Vector3Scale(placed.frame.ahead, figure.scale);
  figure.place = {left.x, 0.0f,         ahead.x, figure.at.x,
                  left.y, figure.scale, ahead.y, figure.at.y,
                  left.z, 0.0f,         ahead.z, figure.at.z,
                  0.0f,   0.0f,         0.0f,    1.0f};
  const rig::Rig own = RigOf(automaton, rig);
  figure.skeleton = RigModel(Skeleton(own, -1));
  figure.rigging = Rigging(own, std::nullopt, figure.skeleton);
  const ModelSkeleton& skeleton = figure.skeleton.skeleton;
  figure.standing.assign(skeleton.bindPose,
                         skeleton.bindPose + skeleton.boneCount);
  skills::Move stance;
  *stance.add_keys() = own.stance();
  Turn(BendAt(stance, 0.0f), FindJoints(figure.skeleton), 1.0f, skeleton,
       figure.standing.data());
  for (const automatons::Act& act : automaton.acts()) {
    std::vector<RiggedMove>& moves = figure.moves.emplace_back();
    for (const std::string& name : act.moves()) {
      if (const automatons::Move* move = FindMove(automaton, name)) {
        moves.push_back(figure.rigging.Of(move->move()));
      }
    }
  }
  const auto bone_of = [&](const std::string& name) {
    for (int bone = 0; bone < static_cast<int>(skeleton.boneCount); ++bone) {
      if (name == skeleton.bones[bone].name) {
        return bone;
      }
    }
    return -1;
  };
  for (const automatons::Spin& spin : automaton.spins()) {
    figure.spins.bones.push_back(std::max(bone_of(spin.joint()), 0));
  }
  figure.spins.keys.push_back(
      {.angles = std::vector<Vector3>(figure.spins.bones.size()),
       .slides = std::vector<Vector3>(figure.spins.bones.size())});
  std::vector<Face> faces;
  std::vector<int> bones;
  uint32_t seed = 5100u + 100u * static_cast<uint32_t>(placed.index);
  for (const Piece& piece : PiecesOf(file, automaton)) {
    std::ranges::copy(FacesOf(piece, ++seed), std::back_inserter(faces));
    bones.resize(faces.size(), bone_of(piece.joint()) + 1);
  }
  for (const Face& face : faces) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      figure.reach =
          std::max(figure.reach, figure.scale * Vector3Length(corner));
    }
  }
  figure.mesh = MeshOf(faces, bones);
}

void Automatons::Pose(Figure& figure, float day) {
  const automatons::Automaton& automaton = figure.automaton;
  const Cue& cue = figure.cue;
  Model& model = figure.skeleton;
  std::ranges::copy(figure.standing, model.currentPose);
  for (int k = 0; k < automaton.spins_size(); ++k) {
    const automatons::Spin& spin = automaton.spins(k);
    const double turns =
        spin.per_minute() * cue.wound / 60.0 + spin.per_day() * day;
    figure.spins.keys[0].angles[k] = Vector3Scale(
        Vector3Normalize(Of(spin.axis())),
        static_cast<float>(2.0 * PI * (turns - std::floor(turns))));
  }
  // The turns of a joint apply from the last to the first, which leaves the
  // axis of a spin upright under a move that leans.
  std::vector<PlayedMove> played = {{.move = &figure.spins}};
  const auto play = [&](int act, double ran, float share) {
    const double ms = 1000.0 * std::max(ran, 0.0);
    for (const RiggedMove& move : figure.moves[act]) {
      played.push_back({.move = &move,
                        .ms = static_cast<float>(
                            move.ms > 0.0f ? std::fmod(ms, move.ms) : ms),
                        .share = share});
    }
  };
  if (cue.before >= 0 && cue.share < 1.0f) {
    // Just short of the end, where a move starts over.
    play(cue.before, cue.before_ran - 1e-3, 1.0f - cue.share);
  }
  play(cue.act, cue.ran, cue.share);
  figure.rigging.Pose(played, Bend(), model);

  figure.bones.assign(1, MatrixIdentity());
  for (int bone = 0; bone < static_cast<int>(model.skeleton.boneCount);
       ++bone) {
    const Vector3& rest = model.skeleton.bindPose[bone].translation;
    const Transform& pose = model.currentPose[bone];
    figure.bones.push_back(MatrixMultiply(
        MatrixMultiply(MatrixTranslate(-rest.x, -rest.y, -rest.z),
                       QuaternionToMatrix(pose.rotation)),
        MatrixTranslate(pose.translation.x, pose.translation.y,
                        pose.translation.z)));
  }
}

void Automatons::Update(double clock, float day, Vector3 eye) {
  playing_.clear();
  bool moved = false;
  // The first update isn't at a full hour.
  const int hour = static_cast<int>(24.0f * day) % 24;
  const bool strikes = hour_ >= 0 && hour != hour_;
  hour_ = hour;
  const int minute = static_cast<int>(24.0f * 60.0f * day);
  for (Figure& figure : figures_) {
    const automatons::Automaton& automaton = figure.automaton;
    if (strikes) {
      figure.struck = clock;
    }
    const Cue cue =
        CueAt(automaton, automaton.hourly() ? clock - figure.struck : clock);
    if (const std::string& sound = automaton.acts(cue.act).sound();
        !sound.empty()) {
      playing_.push_back(
          {.name = sound,
           .at = Vector3Add(figure.at, {0.0f, 1.4f * figure.scale, 0.0f}),
           .seconds = cue.since});
    }
    const float away = Vector3Distance(figure.at, eye);
    const bool near = away < 2.0f * kSeen;
    moved = moved || near != figure.near;
    figure.near = near;
    const bool posed = figure.minute >= 0;
    if (posed && (away > kSeen ||
                  (cue.act == figure.cue.act && cue.ran == figure.cue.ran &&
                   cue.share == figure.cue.share && minute == figure.minute))) {
      continue;
    }
    figure.cue = cue;
    figure.minute = minute;
    Pose(figure, day);
    moved = true;
  }
  if (!moved) {
    return;
  }
  drawn_.Clear();
  for (const Figure& figure : figures_) {
    drawn_.Group();
    if (figure.near) {
      drawn_.Add(figure.mesh, figure.bones, figure.place, {.rimmed = 1.0f});
      for (int m = 0; m < figure.skeleton.meshCount; ++m) {
        // Its bones are the joints alone.
        drawn_.Add(figure.skeleton.meshes[m],
                   std::span(figure.bones).subspan(1), figure.place,
                   {.rimmed = 1.0f});
      }
    }
  }
  drawn_.Send();
}

Instances::Drawn Automatons::Draw(
    Shader shader,
    const std::function<bool(Vector3 at, float reach)>& shown) const {
  return drawn_.Draw(shader, [&](int group) {
    return shown(figures_[group].at, figures_[group].reach);
  });
}

}  // namespace nanommo
