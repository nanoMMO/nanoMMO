#include "client/figures/characters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/corruption.h"
#include "client/figures/crystals.h"
#include "client/figures/figures.h"
#include "client/figures/rig.h"
#include "client/figures/solids.h"
#include "client/figures/swords.h"
#include "client/platform/files.h"
#include "client/render/triangles.h"
#include "common/content/figures.h"
#include "common/content/rig.h"
#include "common/content/skills.h"

namespace nanommo {

namespace {

// The Linen Shirt and the Cloth Trousers of items.txtpb.
constexpr uint32_t kPlainShirt = 8;
constexpr uint32_t kPlainTrousers = 9;

// Die of Chance() that picks a monster's swing. Those of the idles are lower.
constexpr uint32_t kSwingDie = 300;

// Seconds from the pose in the air to the one on the ground, and back for a
// step off an edge.
constexpr float kTouchdown = 0.07f;
constexpr float kStepsOff = 0.12f;

// m/s, up and down, between which the pose of the rise gives way to the fall's.
constexpr float kHangs = 1.0f;
constexpr float kFalls = 4.5f;

// m/s, down, at which wings are in the pose of the sink.
constexpr float kSinks = 4.0f;

// Of the give of a landing, for one who runs on.
constexpr float kRunsOn = 0.6f;

Bend Idling(float seconds, uint32_t seed) {
  const float phase = static_cast<float>(seed % 997) * 0.37f;
  const float t = seconds + phase;
  const auto wave = [t](float hertz, float offset) {
    return std::sin(2.0f * PI * hertz * t + offset);
  };
  const float breath = wave(0.23f, 0.0f);
  const float sway = 0.6f * wave(0.07f, 1.0f) + 0.4f * wave(0.11f, 2.0f);
  const float look = 10.0f * wave(0.05f, 0.5f) + 8.0f * wave(0.083f, 3.1f) +
                     6.0f * wave(0.131f, 4.4f);
  const float nod = 3.0f * wave(0.09f, 2.2f) + 1.5f * breath;
  std::array<Vector3, kJointBones.size()> degrees{};
  degrees[1] = {1.4f * breath, 0.0f, 1.2f * sway};
  degrees[2] = {1.0f * breath, 1.5f * sway, 0.6f * sway};
  degrees[3] = {nod, look, -0.8f * sway};
  degrees[4] = {1.5f * wave(0.17f, 0.3f), 0.0f, -1.5f * breath};
  degrees[5] = {2.5f * wave(0.13f, 1.7f), 0.0f, 0.0f};
  degrees[7] = {1.5f * wave(0.15f, 2.6f), 0.0f, 1.5f * breath};
  degrees[8] = {2.5f * wave(0.12f, 0.9f), 0.0f, 0.0f};
  Bend bend;
  for (std::size_t joint = 0; joint < bend.turns.size(); ++joint) {
    const Vector3 angle = Vector3Scale(degrees[joint], DEG2RAD);
    bend.turns[joint] = QuaternionFromEuler(angle.x, angle.y, angle.z);
  }
  return bend;
}

// Has the figures breathe out of step. Clips and poses are in seconds.
float Offbeat(protocol::Motion motion, float seconds, uint32_t id) {
  return motion == protocol::MOTION_IDLE
             ? seconds + 0.618034f * static_cast<float>(id % 997)
             : seconds;
}

Bend Partly(const Bend& bend, float share) {
  Bend part = bend;
  for (Quaternion& turn : part.turns) {
    turn = QuaternionSlerp(QuaternionIdentity(), turn, share);
  }
  for (auto& [bone, turn] : part.bones) {
    turn = QuaternionSlerp(QuaternionIdentity(), turn, share);
  }
  part.shift = Vector3Scale(bend.shift, share);
  return part;
}

constexpr std::string_view kRightHand = "RightHand";
constexpr std::string_view kLeftHand = "LeftHand";

// In meters from the wrist.
constexpr Vector3 kFist = {-0.06f, -0.01f, 0.0f};

constexpr float kFlash = 2.5f;
constexpr float kRimmed = 1.0f;
// On creatures, whose thin legs would be edge of light for the most part.
constexpr float kMatte = 1.0f;
constexpr float kGhostGlow = 1.5f;

// How far hair stands off the head under a hood, in radii of the head.
constexpr float kTucked = 0.09f;

// In radians, which keeps what's on the back off the horse.
constexpr float kRidingSlant = 55.0f * DEG2RAD;
// In meters, between two blades where they cross on a back.
constexpr float kApart = 0.005f;

// Takes all a bone's corners to one point.
constexpr Matrix kShrunk = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                            0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

// In meters from the top of a polearm or a staff, in the bag's picture.
constexpr float kShownOfLong = 1.3f;

// The last frame of a loop is its first again.
float FrameAt(const ModelAnimation& clip, float time, bool loops) {
  const int frames = clip.keyframeCount > 1 ? clip.keyframeCount - 1 : 1;
  if (!loops) {
    return std::min(time * 60.0f, static_cast<float>(frames - 1));
  }
  return std::fmod(time * 60.0f, static_cast<float>(frames));
}

float GirthOf(const rig::Build& build) {
  return std::max({build.girth(), build.limbs(), build.belly()});
}

// Factor on the width of a part on a bone, or 0 to keep it. `round` is set for
// the belly.
float GirthAt(const rig::Build& build, std::string_view bone, bool* round) {
  *round = bone == "Hips" || bone == "Spine";
  if (bone == "Head") {
    return 0.0f;
  }
  if (*round && build.belly() > 0.0f) {
    return build.belly();
  }
  *round = false;
  return bone == "Hips" || bone.starts_with("Spine") || bone == "Neck"
             ? build.girth()
             : build.limbs();
}

void Thicken(const rig::Build& build, std::string_view bone,
             figures::Shell& shell) {
  for (figures::Ring& ring : *shell.mutable_rings()) {
    bool round = false;
    const auto by = [&](std::string_view joint, bool* rounded) {
      const float girth = GirthAt(build, joint, rounded);
      // The belly reaches this joint too.
      const float belly = joint == "Spine1" ? build.belly() : 0.0f;
      return std::max(girth > 0.0f ? girth : 1.0f, 0.9f * belly);
    };
    const std::string_view on = ring.bone().empty() ? bone : ring.bone();
    const bool trunk = on == "Hips" || on.starts_with("Spine");
    float girth = by(on, &round);
    float deep = round ? girth * std::sqrt(girth) : girth;
    if (ring.share() > 0.0f) {
      bool other = false;
      const float with = by(ring.with(), &other);
      girth = std::lerp(girth, with, ring.share());
      deep = std::lerp(deep, with, ring.share());
    }
    const float depth = ring.depth() > 0.0f ? ring.depth() : ring.width();
    ring.set_depth(
        depth * std::min(deep, std::max(ring.width() / depth, 1.0f) * girth));
    ring.set_width(ring.width() * girth);
    if (trunk) {
      ring.mutable_at()->set_x(ring.at().x() * girth);
      ring.mutable_at()->set_z(ring.at().z() * girth);
    }
  }
}

std::vector<figures::Part> Thickened(std::vector<figures::Part> body,
                                     const rig::Build* build) {
  if (build == nullptr) {
    return body;
  }
  for (figures::Part& part : body) {
    if (part.has_shell()) {
      Thicken(*build, part.bone(), *part.mutable_shell());
      continue;
    }
    bool round = false;
    const float by = GirthAt(*build, part.bone(), &round);
    if (by <= 0.0f) {
      continue;
    }
    if (round && part.flatten() > 0.0f) {
      part.set_flatten(std::min(1.0f, part.flatten() * std::sqrt(by)));
    }
    part.set_start_radius(part.start_radius() * by);
    part.set_end_radius(part.end_radius() * by);
    figures::Offset& size = *part.mutable_size();
    if (round && size.z() < size.x()) {
      size.set_z(std::min(size.x(), size.z() * std::pow(by, 0.3f)));
    }
    size.set_x(size.x() * by);
    size.set_y(size.y() * by);
    size.set_z(size.z() * by);
  }
  return body;
}

std::vector<figures::Part> BodyOf(const figures::Figures& figures,
                                  const rig::Build* build) {
  return Thickened(Unfold(figures.body()), build);
}

std::vector<Vector3> Corners(const Model& weapon,
                             const std::optional<Model>& glow,
                             const Matrix& sized) {
  std::vector<Vector3> corners;
  const auto add = [&](const Mesh& mesh) {
    const auto* at = reinterpret_cast<const Vector3*>(mesh.vertices);
    for (const Vector3& corner : std::span(at, mesh.vertexCount)) {
      corners.push_back(Vector3Transform(corner, sized));
    }
  };
  add(weapon.meshes[0]);
  if (glow) {
    add(glow->meshes[0]);
  }
  return corners;
}

}  // namespace

std::string ContentFolder() { return AppFolder() + "content"; }

Characters::Characters(const rig::Rig& rig, Shader shader,
                       const figures::Figures& figures)
    : figures_(figures), shader_(shader) {
  float thickest = 1.0f;
  const rig::Build* thick = nullptr;
  for (const rig::Build& build : rig.builds()) {
    if (GirthOf(build) > thickest) {
      thickest = GirthOf(build);
      thick = &build;
    }
  }
  const std::vector<figures::Part> hair_body = BodyOf(figures, thick);
  builds_by_id_ = rig.builds_by_id();
  ride_ = rig.ride();
  tread_ = rig.tread();
  swim_ = rig.swim();
  crawl_ = rig.crawl().keys().empty() ? rig.swim() : rig.crawl();
  dive_ = rig.dive().keys().empty() ? rig.swim() : rig.dive();
  for (int build = 0; build < std::max(rig.builds_size(), 1); ++build) {
    const std::vector<rig::Joint> joints = Skeleton(rig, build);
    if (joints.empty()) {
      return;
    }
    Character character{.model = RigModel(joints)};
    if (build < rig.builds_size()) {
      character.build = rig.builds(build);
    }
    // The body comes first, which the death keeps out of the ground.
    Dress(character, figures,
          BodyOf(figures,
                 build < rig.builds_size() ? &rig.builds(build) : nullptr),
          hair_body);
    character.clips = Bake(rig, character.model, &character.clip_count);
    if (character.clip_count < 4) {
      TraceLog(LOG_WARNING, "the rig doesn't have the legs it needs to move");
      Unload(character);
      return;
    }
    character.clip_for = {0, 1, 2, 0, 3};
    Ready(character, rig);
    characters_.push_back(character);
  }
}

Characters::Characters(const rig::Rig& rig, const monsters::Body& body,
                       float height, Shader shader)
    : shader_(shader), height_(height) {
  const std::vector<rig::Joint> joints = Skeleton(rig, 0);
  if (joints.empty() || body.parts().empty()) {
    return;
  }
  Character character{.model = RigModel(joints), .tinted = true};
  const std::vector<figures::Part> parts = Unfold(body.parts());
  nanommo::Dress(character.model, parts, 1.0f, body.blend());
  character.dressed = true;
  character.clips = Bake(rig, character.model, &character.clip_count);
  if (character.clip_count < 4) {
    TraceLog(LOG_WARNING, "the rig doesn't have the legs it needs to move");
    Unload(character);
    return;
  }
  character.clip_for = {0, 1, 2, 0, 3};
  Ready(character, rig);
  if (!body.idles().empty()) {
    character.idles = Idles(body.idles(), character.rigging);
  }
  character.scale = height / HeightOf(rig);
  characters_.push_back(character);
}

void Characters::Ready(Character& character, const rig::Rig& rig) {
  const std::vector<rig::Leg> legs = Legs(rig);
  character.leans = legs.size() >= 4;
  int left_foot = -1;
  int right_foot = -1;
  for (int i = 0; i < static_cast<int>(character.model.skeleton.boneCount);
       ++i) {
    const std::string_view bone = character.model.skeleton.bones[i].name;
    if (bone == kRightHand) {
      character.arms[0].hand = i;
    } else if (bone == kLeftHand) {
      character.arms[1].hand = i;
    }
    if (!legs.empty() && bone == legs[0].ankle()) {
      left_foot = i;
    } else if (legs.size() > 1 && bone == legs[1].ankle()) {
      right_foot = i;
    }
  }
  character.walk_speed = rig.walk().speed();
  character.run_speed = rig.run().speed();
  for (const protocol::Motion motion :
       {protocol::MOTION_WALK, protocol::MOTION_RUN}) {
    character.footfalls[motion] = Footfalls(
        character.clips[character.clip_for[motion]], left_foot, right_foot);
  }
  character.rigging = Rigging(rig, character.build, character.model);
  character.idles = Idles(rig.idles(), character.rigging);
  character.wings = FeatheredWings(rig.wings(), character.model);
  if (rig.has_leaps()) {
    const rig::Leaps& leaps = rig.leaps();
    const auto both = [&character](const skills::Move& move) {
      return std::array{character.rigging.Of(move),
                        character.rigging.Of(move, true)};
    };
    character.leaps = Leaps{.up = {both(leaps.stand()), both(leaps.run())},
                            .fall = character.rigging.Of(leaps.fall()),
                            .land = character.rigging.Stepping(leaps.land())};
  }
  if (rig.has_flight()) {
    const rig::Flight& flight = rig.flight();
    character.flight = Flight{
        .glide = character.rigging.Of(flight.glide()),
        .sink = character.rigging.Of(flight.sink()),
        .beat = character.rigging.Of(flight.beat()),
        .beat_ms = static_cast<float>(flight.beat().keys().rbegin()->at_ms())};
  }
  if (rig.has_dash()) {
    const auto& keys = rig.dash().keys();
    character.dash =
        Darting{.move = character.rigging.Of(rig.dash()),
                .held_ms = static_cast<float>(keys[keys.size() - 2].at_ms()),
                .ends_ms = static_cast<float>(keys[keys.size() - 1].at_ms())};
  }
  character.joints = FindJoints(character.model);
  character.chest = character.joints[skills::CHEST];
  character.arms[0].upper = character.joints[skills::RIGHT_ARM];
  character.arms[0].lower = character.joints[skills::RIGHT_FOREARM];
  character.arms[1].upper = character.joints[skills::LEFT_ARM];
  character.arms[1].lower = character.joints[skills::LEFT_FOREARM];
  if (character.dressed) {
    character.rear = RearOf(character.model.meshes[0]);
  }
  if (character.arms[1].upper >= 0) {
    character.rear.shoulder =
        character.model.skeleton.bindPose[character.arms[1].upper]
            .translation.x;
  }
}

void Characters::Dress(Character& character, const figures::Figures& figures,
                       const std::vector<figures::Part>& body,
                       const std::vector<figures::Part>& hair_body) {
  if (body.empty()) {
    return;
  }
  const float metre = 1.0f / character.scale;
  character.head =
      HeadShape(figures.head(), HeadBallOf(character.model, body, metre));
  nanommo::Dress(character.model, body, metre, 0.0f, character.head);
  for (int i = 0; i < figures.hairs_size(); ++i) {
    const figures::Hair& style = figures.hairs(i);
    if (style.parts().empty() && !style.has_locks()) {
      continue;
    }
    auto made = [&](float most) {
      Model model = character.model;
      model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh)));
      model.meshes[0] =
          style.has_locks()
              ? GrowHair(character.model, hair_body, style.locks(), metre,
                         character.head, most)
              : Parts(character.model, Unfold(style.parts()), metre,
                      character.head);
      return model;
    };
    Garment hair{.model = made(0.0f)};
    hair.rear = RearOf(hair.model.meshes[0]);
    character.hairs[i] = hair;
    if (style.has_locks()) {
      character.tucked[i] = made(kTucked);
    }
  }
  character.dressed = true;
}

Characters::~Characters() {
  for (Character& character : characters_) {
    Unload(character);
  }
  for (auto& [id, weapon] : weapons_) {
    UnloadModel(weapon.model);
    if (weapon.glow) {
      UnloadModel(*weapon.glow);
    }
    if (weapon.picture) {
      UnloadModel(*weapon.picture);
    }
  }
}

void Characters::Unload(Character& character) {
  for (auto& [bone, piece] : character.pieces) {
    UnloadModel(piece.model);
  }
  for (auto& [variant, cells] : character.cells) {
    UnloadMesh(cells);
  }
  for (auto& [id, garment] : character.garments) {
    UnloadMesh(garment.model.meshes[0]);
    MemFree(garment.model.meshes);
    if (garment.hood) {
      UnloadMesh(garment.hood->meshes[0]);
      MemFree(garment.hood->meshes);
    }
  }
  for (auto& [i, hair] : character.hairs) {
    UnloadMesh(hair.model.meshes[0]);
    MemFree(hair.model.meshes);
  }
  for (auto& [i, model] : character.tucked) {
    UnloadMesh(model.meshes[0]);
    MemFree(model.meshes);
  }
  UnloadModelAnimations(character.clips, character.clip_count);
  UnloadModel(character.model);
}

void Characters::Hold(uint32_t id, const items::Look& look) {
  if (!Forged(look)) {
    return;
  }
  const bool tinted = look.has_tint() &&
                      (look.has_sword() || look.has_polearm() ||
                       look.has_axe() || look.has_mace() || look.has_staff());
  const auto upload = [&](const std::vector<Face>& faces) {
    Triangles triangles;
    for (const Face& face : faces) {
      triangles.Add(face.a, face.b, face.c, face.color);
    }
    Model model = LoadModelFromMesh(triangles.Upload());
    if (tinted) {
      model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color =
          GetColor(look.tint());
    }
    return model;
  };
  const Model weapon = upload(ForgeItem(look));
  BoundingBox box = GetModelBoundingBox(weapon);
  std::optional<Model> glow;
  if (const std::vector<Face> glowing = ForgeGlow(look); !glowing.empty()) {
    glow = upload(glowing);
    const BoundingBox gem = GetModelBoundingBox(*glow);
    box = {Vector3Min(box.min, gem.min), Vector3Max(box.max, gem.max)};
  }
  std::optional<Model> picture;
  if (look.has_pole()) {
    picture = upload(ForgeRodAndLine(look.pole()));
  } else if (look.sword().has_crystal()) {
    picture = upload(GrowSwordForPicture(look.sword()));
  }
  const float height = box.max.y - box.min.y;
  const float scale = look.length() / height;
  const Matrix sized = MatrixMultiply(
      MatrixTranslate(0.0f, -(box.min.y + look.grip() * height), 0.0f),
      MatrixScale(scale, scale, scale));
  // At rest the palm is down, with the fingers right and the thumb ahead.
  const float raise = RaiseOf(look) * DEG2RAD;
  const auto gripped = [&](float side) {
    return MatrixMultiply(MatrixMultiply(MatrixRotateX(90.0f * DEG2RAD),
                                         MatrixRotateY(-side * raise)),
                          MatrixTranslate(-side * kFist.x, kFist.y, kFist.z));
  };
  const float middle_x = (box.min.x + box.max.x) / 2.0f;
  const float middle_z = (box.min.z + box.max.z) / 2.0f;
  if (const auto old = weapons_.find(id); old != weapons_.end()) {
    UnloadModel(old->second.model);
    if (old->second.glow) {
      UnloadModel(*old->second.glow);
    }
    if (old->second.picture) {
      UnloadModel(*old->second.picture);
    }
  }
  weapons_[id] = {
      .model = weapon,
      .glow = glow,
      .picture = picture,
      .light = GlowOf(look),
      .sized = sized,
      .grips = {gripped(-1.0f), gripped(1.0f)},
      .sling =
          SlingOf(Corners(weapon, glow, sized),
                  look.has_polearm() || look.has_staff() || look.has_pole()),
      .hilt = {middle_x, box.min.y + 1.5f * look.grip() * height, middle_z},
      .tip = {middle_x, box.max.y, middle_z},
      .lean = look.has_flask()  ? 0.0f
              : look.has_fish() ? -66.0f
                                : -45.0f,
      .shown = look.has_polearm() || look.has_staff()
                   ? std::min(1.0f, kShownOfLong / look.length())
                   : 1.0f};
}

void Characters::Arm(uint32_t id, const items::Look& look) {
  Hold(id, look);
  armed_ = id;
}

void Characters::MoveAt(float walk, float run) {
  for (Character& character : characters_) {
    character.walks_at = walk;
    character.runs_at = run;
  }
}

void Characters::SwingWith(const skills::Skill& skill,
                           const monsters::Fight& fight,
                           const items::Weapon& weapon) {
  const skills::Move& move = skill.look().move();
  if (move.keys().empty() || fight.hit_ms() == 0 ||
      fight.hit_ms() >= fight.swing_ms() || characters_.empty()) {
    return;
  }
  const auto move_ms = static_cast<float>(move.keys().rbegin()->at_ms());
  const auto hit_ms = static_cast<float>(fight.hit_ms());
  const auto swing_ms = static_cast<float>(fight.swing_ms());
  float move_hit_ms = move_ms * hit_ms / swing_ms;
  if (skill.effect().weapon() && skill.effect().pace() > 0.0f &&
      weapon.hit_ms() > 0) {
    move_hit_ms = std::min(
        skill.effect().pace() * static_cast<float>(weapon.hit_ms()), move_ms);
  } else if (!skill.effect().weapon() && skill.effect().hit_ms() > 0) {
    move_hit_ms =
        std::min(static_cast<float>(skill.effect().hit_ms()), move_ms);
  }
  const Character& character = characters_.front();
  const std::optional<Mark> mark = MarkOf(character, Figure());
  const auto measured = [&](RiggedMove rigged) {
    if (mark) {
      const Pose rest = PoseFor(character, protocol::MOTION_IDLE, 0.0f);
      Model model = character.model;
      Blend(*rest.clip, rest.frame, *rest.clip, rest.frame, 1.0f, model);
      character.rigging.Measure(rigged, mark->tip, model);
    }
    return rigged;
  };
  const bool handed = character.arms[0].hand >= 0;
  std::vector<RiggedMove> moves;
  const auto learn = [&](const skills::Move& variant) {
    moves.push_back(measured(character.rigging.Stepping(variant)));
    if (!handed) {
      moves.push_back(character.rigging.Stepping(variant, true));
    }
  };
  learn(move);
  for (const skills::Move& variant : skill.look().variants()) {
    learn(variant);
  }
  std::vector<RiggedMove> casts;
  for (const skills::Cast& cast : skill.look().casts()) {
    casts.push_back(measured(character.rigging.Stepping(cast.move())));
  }
  swing_ = Swing{.moves = std::move(moves),
                 .sides = handed ? 1u : 2u,
                 .move_hit_ms = move_hit_ms,
                 .move_ms = move_ms,
                 .hit_ms = hit_ms,
                 .swing_ms = swing_ms,
                 .casts = std::move(casts)};
}

std::optional<Mark> Characters::MarkOf(const Character& character,
                                       const Figure& figure) const {
  const Weapon* weapon = HeldIn(0, figure);
  if (weapon == nullptr || character.arms[0].hand < 0) {
    return std::nullopt;
  }
  const float metre = 1.0f / character.scale;
  Mark mark{.tip = Vector3Transform(
                weapon->tip, MatrixMultiply(weapon->sized, weapon->grips[0])),
            .metre = metre};
  if (figure.aim) {
    const float x = figure.aim->x - figure.position.x;
    const float z = figure.aim->z - figure.position.z;
    const float sine = std::sin(figure.yaw);
    const float cosine = std::cos(figure.yaw);
    mark.at = Vector3{metre * (x * cosine - z * sine), metre * figure.aim->y,
                      metre * (x * sine + z * cosine)};
  }
  return mark;
}

uint32_t Characters::WeaponOf(const Figure& figure) const {
  return figure.weapon != 0 ? figure.weapon : armed_;
}

const Characters::Weapon* Characters::HeldIn(std::size_t hand,
                                             const Figure& figure) const {
  if (hand == 1) {
    return SecondOf(figure);
  }
  const auto held = weapons_.find(WeaponOf(figure));
  return held != weapons_.end() ? &held->second : nullptr;
}

const Characters::Weapon* Characters::SecondOf(const Figure& figure) const {
  for (const uint32_t item : figure.wearing) {
    if (const auto held = weapons_.find(item); held != weapons_.end()) {
      return &held->second;
    }
  }
  return nullptr;
}

float Characters::ShoulderOf(const Character& character, const Mesh& mesh) {
  const int arm = character.arms[1].upper;
  if (arm < 0) {
    return 0.0f;
  }
  // The arms of the rig point to the sides.
  const Vector3 joint = character.model.skeleton.bindPose[arm].translation;
  const float near = 0.03f / character.scale;
  float reach = 0.0f;
  const auto* corners = reinterpret_cast<const Vector3*>(mesh.vertices);
  for (const Vector3& corner : std::span(corners, mesh.vertexCount)) {
    if (std::abs(corner.x - joint.x) < near &&
        std::abs(corner.z - joint.z) < 2.0f * near) {
      reach = std::max(reach, corner.y - joint.y);
    }
  }
  return reach * character.scale;
}

void Characters::Wear(uint32_t id, const items::Look& look, items::Slot slot) {
  if (look.parts().empty()) {
    return;
  }
  const std::vector<figures::Part> unfolded = Unfold(look.parts());
  const std::vector<figures::Part> hood = Unfold(look.hood());
  for (Character& character : characters_) {
    auto made = [&](const std::vector<figures::Part>& parts) {
      Model model = character.model;
      model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh)));
      model.meshes[0] =
          Parts(character.model,
                Thickened(parts, character.build ? &*character.build : nullptr),
                1.0f / character.scale, character.head);
      return model;
    };
    Garment garment{.model = made(unfolded), .dyed = look.dyed(), .slot = slot};
    if (!hood.empty()) {
      garment.hood = made(hood);
      garment.hood_rear = RearOf(garment.hood->meshes[0]);
    }
    garment.rear = RearOf(garment.model.meshes[0]);
    garment.cloak = look.has_cloak();
    if (slot == items::SLOT_BODY) {
      garment.shoulder = ShoulderOf(character, garment.model.meshes[0]);
    }
    garment.covers_hair = look.covers_hair();
    garment.tucks_hair = look.tucks_hair();
    garment.covers_hood = look.covers_hood();
    if (slot == items::SLOT_OFF_HAND) {
      garment.plate = PlateOf(garment.model.meshes[0]);
    }
    character.garments[id] = garment;
  }
}

void Characters::Loosen(const monsters::Body& body) {
  const std::vector<figures::Part> parts = Unfold(body.parts());
  for (Character& character : characters_) {
    for (auto& [bone, piece] : character.pieces) {
      UnloadModel(piece.model);
    }
    character.pieces.clear();
    const Model& model = character.model;
    const int count = static_cast<int>(model.skeleton.boneCount);
    // The bone that each comes off at, or -1 for one that stays.
    std::vector<int> off_at(count, -1);
    for (const monsters::Piece& piece : body.pieces()) {
      const int bone = BoneNamed(model, piece.bone().c_str());
      if (bone >= 0) {
        off_at[bone] = bone;
      }
    }
    // A parent comes before its bones, and a bone's own piece goes before its
    // parent's.
    for (int bone = 0; bone < count; ++bone) {
      const int parent = model.skeleton.bones[bone].parent;
      if (off_at[bone] < 0 && parent >= 0) {
        off_at[bone] = off_at[parent];
      }
    }
    for (int at = 0; at < count; ++at) {
      if (off_at[at] != at) {
        continue;
      }
      std::vector<figures::Part> own;
      for (const figures::Part& part : parts) {
        const int bone = BoneNamed(model, part.bone().c_str());
        if (bone >= 0 && off_at[bone] == at) {
          own.push_back(part);
        }
      }
      Piece piece{.model = LoadModelFromMesh(
                      Loosened(model, own, 1.0f, at, character.scale))};
      for (int bone = 0; bone < count; ++bone) {
        if (off_at[bone] == at) {
          piece.bones.push_back(bone);
        }
      }
      character.pieces.emplace(at, std::move(piece));
    }
  }
}

int Characters::BoneOf(std::string_view joint) const {
  return characters_.empty()
             ? -1
             : BoneNamed(characters_[0].model, std::string(joint).c_str());
}

std::vector<Vector3> Characters::CornersOf(int bone) const {
  std::vector<Vector3> corners;
  if (characters_.empty() || !characters_[0].pieces.contains(bone)) {
    return corners;
  }
  const Mesh& mesh = characters_[0].pieces.at(bone).model.meshes[0];
  // A corner is in each of the triangles that meet at it.
  std::set<std::array<int, 3>> seen;
  for (int i = 0; i < mesh.vertexCount; ++i) {
    const Vector3 corner{mesh.vertices[3 * i], mesh.vertices[3 * i + 1],
                         mesh.vertices[3 * i + 2]};
    if (seen.insert({static_cast<int>(std::lround(corner.x * 1e4f)),
                     static_cast<int>(std::lround(corner.y * 1e4f)),
                     static_cast<int>(std::lround(corner.z * 1e4f))})
            .second) {
      corners.push_back(corner);
    }
  }
  return corners;
}

Color Characters::ShadeOf(int bone) const {
  if (characters_.empty() || !characters_[0].pieces.contains(bone)) {
    return WHITE;
  }
  const Mesh& mesh = characters_[0].pieces.at(bone).model.meshes[0];
  // By how much of the surface each color has.
  std::map<std::array<unsigned char, 3>, float> shades;
  for (int i = 0; i + 2 < mesh.vertexCount; i += 3) {
    const Vector3* corner = reinterpret_cast<const Vector3*>(mesh.vertices) + i;
    const unsigned char* color = mesh.colors + 4 * i;
    shades[{color[0], color[1], color[2]}] += Vector3Length(
        Vector3CrossProduct(Vector3Subtract(corner[1], corner[0]),
                            Vector3Subtract(corner[2], corner[0])));
  }
  const auto most = std::ranges::max_element(
      shades, {}, [](const auto& shade) { return shade.second; });
  return most == shades.end()
             ? WHITE
             : Color{most->first[0], most->first[1], most->first[2], 255};
}

Placing Characters::BoneAt(const Figure& figure, int bone) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Vector3 joint = character.model.skeleton.bindPose[bone].translation;
  const float size = 1.0f / character.scale;
  // From a piece's own meters to the model's rest, its pose and the world.
  const Matrix placed = MatrixMultiply(
      MatrixMultiply(MatrixMultiply(MatrixScale(size, size, size),
                                    MatrixTranslate(joint.x, joint.y, joint.z)),
                     character.model.boneMatrices[bone]),
      Placed(character, figure));
  return {.at = Vector3Transform({0.0f, 0.0f, 0.0f}, placed),
          .turn = QuaternionNormalize(QuaternionFromMatrix(placed))};
}

void Characters::Learn(uint32_t skill, const skills::Look& look) {
  if (!look.move().keys().empty()) {
    moves_[skill] = look.move();
  }
}

void Characters::LearnEmote(const skills::Emote& emote) {
  emotes_[emote.id()] = emote;
}

float Characters::Pace(const Character& character, protocol::Motion motion) {
  const bool running = motion == protocol::MOTION_RUN;
  const float gait = running ? character.run_speed : character.walk_speed;
  const float moves = running ? character.runs_at : character.walks_at;
  if (gait <= 0.0f || moves <= 0.0f) {
    return character.scale;
  }
  return character.scale * (gait / moves);
}

Characters::Pose Characters::PoseFor(const Character& character,
                                     protocol::Motion motion, float time) {
  if (motion == protocol::MOTION_SKILL) {
    motion = protocol::MOTION_IDLE;
  }
  const int index =
      motion >= 0 && motion < std::ssize(character.clip_for) ? motion : 0;
  const ModelAnimation& clip = character.clips[character.clip_for[index]];
  if (motion == protocol::MOTION_WALK || motion == protocol::MOTION_RUN) {
    time /= Pace(character, motion);
  }
  return {&clip, FrameAt(clip, time, index != protocol::MOTION_DEAD)};
}

std::optional<Gait> Characters::GaitOf(const Figure& figure) const {
  if (characters_.empty() || figure.swim != Swim::kNone || figure.leap.aloft ||
      (figure.to != protocol::MOTION_WALK &&
       figure.to != protocol::MOTION_RUN)) {
    return std::nullopt;
  }
  const Character& character = For(figure);
  const ModelAnimation& clip = character.clips[character.clip_for[figure.to]];
  const float frames = static_cast<float>(std::max(clip.keyframeCount - 1, 1));
  return Gait{
      .loops = figure.to_time * 60.0f / frames / Pace(character, figure.to),
      .footfalls = character.footfalls[figure.to]};
}

const Characters::Character& Characters::For(const Figure& figure) const {
  uint32_t which = figure.npc ? figure.kind : figure.id;
  if (figure.features && figure.features->build) {
    which = *figure.features->build;
  }
  if (!(figure.features && figure.features->build) && builds_by_id_ > 0) {
    which %= std::min<uint32_t>(builds_by_id_, characters_.size());
  }
  return characters_[which % characters_.size()];
}

void Characters::PoseAs(const Character& character,
                        const Figure& figure) const {
  PoseBody(character, figure);
  Carry(character, figure);
}

bool Characters::Covered(const Character& character, const Figure& figure,
                         bool Garment::*covers) {
  return std::ranges::any_of(figure.wearing, [&](uint32_t item) {
    const auto worn = character.garments.find(item);
    return worn != character.garments.end() && worn->second.*covers;
  });
}

Rear Characters::RearUnder(const Character& character, const Figure& figure) {
  Rear rear = character.rear;
  if (figure.features && !Covered(character, figure, &Garment::covers_hair)) {
    const auto hair = character.hairs.find(figure.features->hair);
    if (hair != character.hairs.end()) {
      // It falls over what's on the back.
      rear.head = std::max(rear.head, hair->second.rear.head);
    }
  }
  bool cloaked = false;
  Rear hood;
  for (const uint32_t item : figure.wearing) {
    const auto worn = character.garments.find(item);
    if (worn != character.garments.end()) {
      rear.Cover(worn->second.rear);
      hood.Cover(worn->second.hood_rear);
      cloaked = cloaked || worn->second.cloak;
    }
  }
  if (cloaked) {
    rear.Cloak();
  }
  if (!Covered(character, figure, &Garment::covers_hood)) {
    rear.Cover(hood);
  }
  return rear;
}

const Characters::Garment* Characters::ShieldOf(const Character& character,
                                                const Figure& figure) {
  for (const uint32_t item : figure.wearing) {
    const auto worn = character.garments.find(item);
    if (worn != character.garments.end() &&
        worn->second.slot == items::SLOT_OFF_HAND) {
      return &worn->second;
    }
  }
  return nullptr;
}

void Characters::Carry(const Character& character, const Figure& figure) const {
  const Weapon* main = HeldIn(0, figure);
  const Weapon* second = HeldIn(1, figure);
  const Garment* shield =
      second == nullptr ? ShieldOf(character, figure) : nullptr;
  const bool away =
      figure.stows[0].share > 0.0f || figure.stows[1].share > 0.0f;
  const Rear rear = away ? RearUnder(character, figure) : Rear();
  for (std::size_t hand = 0; hand < carried_.size(); ++hand) {
    const ArmBones& arm = character.arms[hand];
    const Weapon* weapon = hand == 0 ? main : second;
    const bool flat = hand == 1 && shield != nullptr;
    if (arm.hand < 0 || (weapon == nullptr && !flat)) {
      continue;
    }
    const float side = hand == 0 ? -1.0f : 1.0f;
    const Matrix* bones = character.model.boneMatrices;
    Load load{.held = flat ? bones[arm.lower]
                           : InHand(character, arm.hand, weapon->grips[hand])};
    const Stow& stow = figure.stows[hand];
    carried_[hand] = load.held;
    if (stow.share <= 0.0f) {
      continue;
    }
    const Matrix& chest = bones[character.chest];
    Rear under = rear;
    if (flat) {
      const Transform& wrist = character.model.skeleton.bindPose[arm.hand];
      load.grip = Vector3Subtract(wrist.translation, kFist);
      load.take = Vector3Add(shield->plate.middle, {0.1f, 0.0f, 0.12f});
      load.hung = MatrixMultiply(OnBack(shield->plate, under), chest);
    } else {
      const float below = hand == 1 && main != nullptr
                              ? 2.0f * main->sling.slim + kApart
                          : shield != nullptr ? shield->plate.thick
                                              : 0.0f;
      under.high += below;
      under.low += below;
      load.take.y = weapon->sling.take;
      Sling sling = weapon->sling;
      if (figure.riding) {
        sling.slant = std::max(sling.slant, kRidingSlant);
      }
      load.hung = MatrixMultiply(OnBack(sling, under, side), chest);
    }
    carried_[hand] = load.hung;
    if (stow.share >= 1.0f) {
      continue;
    }
    const float climb = stow.Climb();
    const Way way = flat ? FlatWayOf(load, chest, side)
                         : WayOf(load, chest, side, weapon->sling.upright);
    if (!stow.hung()) {
      carried_[hand] = CarriedAt(load, way, climb);
    }
    Model model = character.model;
    Reach(arm, HandAt(load, way, 0.0f), HandAt(load, way, climb), way.elbow,
          climb, model);
  }
}

void Characters::PoseBody(const Character& character,
                          const Figure& figure) const {
  if (figure.riding) {
    const Pose rest = PoseFor(character, protocol::MOTION_IDLE, figure.to_time);
    Model seated = character.model;
    Blend(*rest.clip, rest.frame, *rest.clip, rest.frame, 1.0f, seated);
    Apply(Partly(BendAt(ride_, 0.0f), figure.seated), character.joints,
          1.0f / character.scale, seated);
    return;
  }
  if (const float afloat = Afloat(figure);
      afloat > 0.0f && figure.to != protocol::MOTION_DEAD) {
    const Pose dry = PoseFor(character, figure.to, figure.to_time);
    const Pose rest = PoseFor(character, protocol::MOTION_IDLE, 0.0f);
    Model floating = character.model;
    Blend(*dry.clip, dry.frame, *rest.clip, rest.frame, afloat, floating);
    Apply(Partly(SwimmingBend(figure), afloat), character.joints,
          1.0f / character.scale, floating);
    return;
  }
  const float dashes = Dashes(character, figure);
  const float airborne = Airborne(character, figure) * (1.0f - dashes);
  if (airborne > 0.0f || dashes > 0.0f) {
    const Pose gait = PoseFor(character, figure.to, figure.to_time);
    const Pose rest = PoseFor(character, protocol::MOTION_IDLE, 0.0f);
    Model moving = character.model;
    Blend(*gait.clip, gait.frame, *rest.clip, rest.frame, airborne + dashes,
          moving);
    PoseLeap(character, figure, airborne);
    if (character.dash && dashes > 0.0f) {
      if (figure.to == protocol::MOTION_IDLE && airborne <= 0.0f) {
        PoseIdle(character, figure, false, 1.0f - dashes, 1.0f - dashes);
      }
      const PlayedMove dash{.move = &character.dash->move,
                            .ms = 1000.0f * figure.rush.since};
      character.rigging.Pose(std::span(&dash, 1), Bend(), moving);
    }
    Spread(character, figure);
    SkinBones(moving);
    return;
  }
  const Pose from = PoseFor(character, figure.from,
                            Offbeat(figure.from, figure.from_time, figure.id));
  const Pose to = PoseFor(character, figure.to,
                          Offbeat(figure.to, figure.to_time, figure.id));
  // Players share the model's bones, which are posed right before each draw.
  Model model = character.model;
  Blend(*from.clip, from.frame, *to.clip, to.frame, figure.blend, model);
  const float metre = 1.0f / character.scale;
  if (figure.from == protocol::MOTION_IDLE && figure.blend < 1.0f) {
    PoseIdle(character, figure, true, 1.0f - figure.blend);
  }
  const auto move = moves_.find(figure.to_skill);
  if (swing_) {
    PoseFight(character, figure);
  } else if (figure.to == protocol::MOTION_SKILL && move != moves_.end()) {
    Turn(BendAt(move->second, figure.to_time * 1000.0f), character.joints,
         metre, model.skeleton, model.currentPose);
  }
  if (figure.to == protocol::MOTION_IDLE) {
    PoseIdle(character, figure, false, figure.blend);
  }
  if (figure.glance != 0.0f) {
    Bend glance;
    glance.turns[skills::HEAD] =
        QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, figure.glance);
    Turn(glance, character.joints, metre, model.skeleton, model.currentPose);
  }
  PoseLeap(character, figure, 0.0f);
  Spread(character, figure);
  SkinBones(model);
}

void Characters::Spread(const Character& character, const Figure& figure) {
  const Leap& leap = figure.leap;
  if (character.wings.empty() || leap.open <= 0.0f) {
    return;
  }
  const float sinks = std::clamp(-leap.climb / kSinks, 0.0f, 1.0f);
  const WingPose flying =
      character.wings.Flying(leap.beats, leap.beating, sinks);
  // They stay up until they are nearly folded.
  constexpr float kStaysUp = 1.7f;
  const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
  const WingPose& folded = character.wings.folded();
  WingPose pose = Mix(folded, flying, smooth(leap.open));
  pose.raise = Lerp(folded.raise, flying.raise,
                    smooth(std::min(kStaysUp * leap.open, 1.0f)));
  Model model = character.model;
  character.wings.Pose(pose, model.skeleton, model.currentPose);
}

float Characters::Dashes(const Character& character, const Figure& figure) {
  if (!character.dash || figure.to == protocol::MOTION_SKILL ||
      figure.to == protocol::MOTION_ATTACK ||
      figure.to == protocol::MOTION_DEAD) {
    return 0.0f;
  }
  const Darting& dash = *character.dash;
  return 1.0f - std::clamp((1000.0f * figure.rush.since - dash.held_ms) /
                               (dash.ends_ms - dash.held_ms),
                           0.0f, 1.0f);
}

float Characters::Airborne(const Character& character, const Figure& figure) {
  const bool leaps = figure.to == protocol::MOTION_IDLE ||
                     figure.to == protocol::MOTION_WALK ||
                     figure.to == protocol::MOTION_RUN;
  if (!character.leaps || !leaps) {
    return 0.0f;
  }
  const Leap& leap = figure.leap;
  if (!leap.aloft) {
    return std::clamp(1.0f - leap.down / kTouchdown, 0.0f, 1.0f);
  }
  // A push from the ground shows at once.
  return leap.fell ? std::clamp((leap.up - Leap::kFell) / kStepsOff, 0.0f, 1.0f)
                   : 1.0f;
}

void Characters::PoseLeap(const Character& character, const Figure& figure,
                          float airborne) {
  if (!character.leaps) {
    return;
  }
  const Leap& leap = figure.leap;
  Model model = character.model;
  std::vector<PlayedMove> moves;
  const float wings = character.flight ? airborne * leap.wings : 0.0f;
  const float jumps = airborne - wings;
  if (jumps > 0.0f) {
    const float falls =
        std::clamp((kHangs - leap.climb) / (kHangs + kFalls), 0.0f, 1.0f);
    moves.push_back(
        {.move = &character.leaps->up[leap.ran ? 1 : 0][leap.count % 2],
         .ms = 1000.0f * leap.up,
         .share = jumps * (1.0f - falls)});
    moves.push_back({.move = &character.leaps->fall, .share = jumps * falls});
  }
  if (character.flight && wings > 0.0f) {
    const Flight& flight = *character.flight;
    const float sinks = std::clamp(-leap.climb / kSinks, 0.0f, 1.0f);
    moves.push_back({.move = &flight.glide, .share = wings * (1.0f - sinks)});
    moves.push_back({.move = &flight.sink, .share = wings * sinks});
    moves.push_back(
        {.move = &flight.beat,
         .ms = flight.beat_ms * (leap.beats - std::floor(leap.beats)),
         .share = wings * leap.beating});
  }
  if (!leap.aloft && leap.impact > 0.0f) {
    const bool goes = figure.to != protocol::MOTION_IDLE;
    moves.push_back(
        {.move = &character.leaps->land,
         .ms = 1000.0f * leap.down,
         .share = (1.0f - airborne) * leap.impact * (goes ? kRunsOn : 1.0f)});
  }
  if (!moves.empty()) {
    character.rigging.Pose(moves, Bend(), model);
  }
}

PlayedMove Characters::SwingAt(const Swing& swing, const Figure& figure) {
  const float ms = figure.to_time * 1000.0f;
  const float into = std::fmod(ms, swing.swing_ms);
  const float die =
      Chance(figure.id, static_cast<uint32_t>(ms / swing.swing_ms), kSwingDie);
  const std::size_t among = figure.variant ? swing.sides : swing.moves.size();
  const std::size_t drawn =
      figure.variant.value_or(0) * swing.sides +
      static_cast<std::size_t>(die * static_cast<float>(among));
  const float at =
      into < swing.hit_ms
          ? into * swing.move_hit_ms / swing.hit_ms
          : swing.move_hit_ms + (into - swing.hit_ms) *
                                    (swing.move_ms - swing.move_hit_ms) /
                                    (swing.swing_ms - swing.hit_ms);
  return {.move = &swing.moves[drawn % swing.moves.size()], .ms = at};
}

void Characters::PoseFight(const Character& character,
                           const Figure& figure) const {
  const auto cast = [&](protocol::Motion motion, uint32_t skill) {
    return motion == protocol::MOTION_SKILL && skill > 0 &&
                   skill <= swing_->casts.size()
               ? &swing_->casts[skill - 1]
               : nullptr;
  };
  // A skill lands as the figure leaves it, and its move ends in the blend.
  const float left = figure.to == protocol::MOTION_DEAD
                         ? 1.0f - figure.blend
                         : 1.0f - Eased(skills::GATHER, figure.blend);
  std::vector<PlayedMove> moves;
  const RiggedMove* leaving = cast(figure.from, figure.from_skill);
  if (leaving != nullptr && left > 0.0f) {
    moves.push_back(
        {.move = leaving, .ms = figure.from_time * 1000.0f, .share = left});
  }
  if (const RiggedMove* casts = cast(figure.to, figure.to_skill);
      casts != nullptr) {
    moves.push_back({.move = casts, .ms = figure.to_time * 1000.0f});
  } else if (swing_ && figure.to == protocol::MOTION_ATTACK) {
    PlayedMove& swing = moves.emplace_back(SwingAt(*swing_, figure));
    swing.share = moves.size() > 1 ? 1.0f - left : 1.0f;
  }
  if (!moves.empty()) {
    Model model = character.model;
    const std::optional<Mark> mark = MarkOf(character, figure);
    character.rigging.Pose(moves, Bend(), model, mark ? &*mark : nullptr);
  }
}

void Characters::PoseIdle(const Character& character, const Figure& figure,
                          bool leaving, float share, float moved) const {
  const float seconds = leaving ? figure.from_time : figure.to_time;
  const float metre = 1.0f / character.scale;
  Model model = character.model;
  const auto held = [&](const skills::Move& move, bool loops, float by) {
    const float ms = seconds * 1000.0f;
    const float length = static_cast<float>(move.keys().rbegin()->at_ms());
    const float at = !loops ? ms : length > 0.0f ? std::fmod(ms, length) : 0.0f;
    Turn(Partly(BendAt(move, at), by), character.joints, metre, model.skeleton,
         model.currentPose);
  };
  // An emote starts from its first key and blends out.
  const float played = leaving ? share : moved;
  const auto emote = emotes_.find(leaving ? figure.from_emote : figure.emote);
  if (emote != emotes_.end()) {
    held(emote->second.move(), emote->second.ending() == skills::Emote::LOOP,
         played);
    return;
  }
  const auto stance = moves_.find(leaving ? figure.from_stance : figure.stance);
  if (stance != moves_.end() && !stance->second.keys().empty()) {
    held(stance->second, true, played);
    return;
  }
  const Idles& idles = character.idles;
  std::vector<Idles::Playing> playing;
  if (!figure.pose.empty()) {
    playing = idles.Held(figure.pose);
  } else if (leaving ? figure.from_petted : figure.petted) {
    playing = idles.Petted(seconds);
  } else if (!idles.empty()) {
    const bool weapon = HeldIn(0, figure) != nullptr;
    const bool off_hand =
        HeldIn(1, figure) != nullptr || ShieldOf(character, figure) != nullptr;
    playing =
        idles.At(figure.id, seconds,
                 idles.readies() ? HandsOf(figure, weapon, off_hand, leaving)
                                 : Hands{.full = weapon || off_hand});
  }
  std::vector<PlayedMove> moves;
  for (const Idles::Playing& idle : playing) {
    PlayedMove& move = moves.emplace_back(idles.MoveOf(idle));
    move.share *= played;
  }
  character.rigging.Pose(
      moves, Partly(Idling(seconds, figure.id), share * idles.Calm(playing)),
      model);
}

float Characters::Afloat(const Figure& figure) const {
  // A fighter keeps the pose of the skill where they can still stand.
  const bool swims = figure.to == protocol::MOTION_IDLE ||
                     figure.to == protocol::MOTION_WALK ||
                     figure.to == protocol::MOTION_RUN ||
                     figure.to == protocol::MOTION_DEAD;
  return swims && !tread_.keys().empty() && !swim_.keys().empty()
             ? figure.afloat
             : 0.0f;
}

Bend Characters::SwimmingBend(const Figure& figure) const {
  const float cycle = figure.strokes - std::floor(figure.strokes);
  const auto at = [cycle](const skills::Move& move) {
    return BendAt(move,
                  cycle * static_cast<float>(move.keys().rbegin()->at_ms()));
  };
  const Stroke stroke = StrokeOf(figure);
  if (stroke.share <= 0.0f) {
    return at(tread_);
  }
  Bend bend = at(swim_);
  if (stroke.crawl > 0.0f) {
    bend = Mix(bend, at(crawl_), stroke.crawl);
  }
  if (stroke.dive > 0.0f) {
    bend = Mix(bend, at(dive_), stroke.dive);
  }
  return Mix(at(tread_), bend, stroke.share);
}

Matrix Characters::Placed(const Character& character,
                          const Figure& figure) const {
  const float scale = character.scale;
  const float afloat = Afloat(figure);
  const bool dead = figure.to == protocol::MOTION_DEAD;
  // About the waist, which stays at its depth. A dead body lies at its soles'
  // height, and floats up by the same.
  const Stroke stroke = StrokeOf(figure);
  const float raised =
      dead ? kWaist * std::min(figure.to_time, 1.0f) : stroke.lift;
  const Matrix swimming = MatrixMultiply(
      MatrixMultiply(MatrixTranslate(0.0f, -kWaist, 0.0f),
                     MatrixRotateX(dead ? 0.0f : afloat * stroke.pitch)),
      MatrixTranslate(0.0f, kWaist + afloat * raised, 0.0f));
  const Vector3 across{std::cos(figure.lean_yaw), 0.0f,
                       -std::sin(figure.lean_yaw)};
  return MatrixMultiply(
      MatrixMultiply(
          MatrixMultiply(
              MatrixMultiply(
                  MatrixMultiply(MatrixScale(scale, scale, scale), swimming),
                  MatrixRotateX(character.leans ? -figure.slope : 0.0f)),
              MatrixRotateY(figure.yaw)),
          MatrixRotate(across, figure.lean)),
      MatrixTranslate(figure.position.x, figure.position.y + figure.lift,
                      figure.position.z));
}

Matrix Characters::InHand(const Character& character, int hand_bone,
                          const Matrix& grip) {
  const Transform& hand = character.model.currentPose[hand_bone];
  const Matrix bone = MatrixMultiply(
      MatrixMultiply(MatrixScale(hand.scale.x, hand.scale.y, hand.scale.z),
                     QuaternionToMatrix(hand.rotation)),
      MatrixTranslate(hand.translation.x, hand.translation.y,
                      hand.translation.z));
  return MatrixMultiply(grip, bone);
}

std::optional<std::pair<Vector3, Vector3>> Characters::Blade(
    const Figure& figure) const {
  const Weapon* held = HeldIn(0, figure);
  if (characters_.empty() || held == nullptr) {
    return std::nullopt;
  }
  const Character& character = For(figure);
  if (character.arms[0].hand < 0) {
    return std::nullopt;
  }
  PoseAs(character, figure);
  const Matrix world = MatrixMultiply(MatrixMultiply(held->sized, carried_[0]),
                                      Placed(character, figure));
  return std::pair{Vector3Transform(held->hilt, world),
                   Vector3Transform(held->tip, world)};
}

// In meters round a fist, as far as the grip of a sword sticks out.
constexpr float kGrip = 0.13f;

// How far up its way a hand is behind the shoulder.
constexpr float kOver = 0.6f;

std::optional<Slung> Characters::SlungIn(const Character& character,
                                         const Figure& figure, std::size_t hand,
                                         const Matrix& placed) const {
  const Stow& stow = figure.stows[hand];
  if (character.arms[hand].hand < 0 || (!stow.hung() && stow.Climb() < kOver)) {
    return std::nullopt;
  }
  const Matrix world = MatrixMultiply(carried_[hand], placed);
  if (const Weapon* held = HeldIn(hand, figure); held != nullptr) {
    return Slung{.from = Vector3Transform({0, held->sling.foot, 0}, world),
                 .to = Vector3Transform({0, held->sling.tip, 0}, world),
                 .wide = held->sling.wide,
                 .thick = std::max(held->sling.slim, held->sling.thick)};
  }
  const Garment* shield = hand == 1 ? ShieldOf(character, figure) : nullptr;
  if (shield == nullptr) {
    return std::nullopt;
  }
  const Vector3 middle = Vector3Transform(shield->plate.middle, world);
  return Slung{
      .from = middle, .to = middle, .wide = shield->plate.reach, .thick = 0.0f};
}

Torso Characters::TorsoOf(const Figure& figure) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Matrix placed = Placed(character, figure);
  const ModelSkeleton& skeleton = character.model.skeleton;
  const auto at = [&](std::string_view joint) {
    int i = 0;
    while (i + 1 < static_cast<int>(skeleton.boneCount) &&
           joint != skeleton.bones[i].name) {
      ++i;
    }
    return character.model.currentPose[i].translation * placed;
  };
  const auto share = [](float given, float otherwise) {
    return given > 0.0f ? given : otherwise;
  };
  const rig::Build build = character.build.value_or(rig::Build());
  const float girth = share(build.girth(), 1.0f);
  const float belly = share(build.belly(), girth);
  const float thick = share(build.limbs(), 1.0f);
  const Vector3 hips = at("Hips");
  const Vector3 neck = at("Neck");
  const Vector3 waist = Vector3Lerp(hips, neck, 0.3f);
  std::vector<Limb> limbs = {
      {hips, waist, 0.155f * belly},
      {waist, Vector3Lerp(hips, neck, 0.6f), 0.15f * girth}};
  float shoulder = 0.0f;
  for (const uint32_t item : figure.wearing) {
    if (const auto worn = character.garments.find(item);
        worn != character.garments.end()) {
      shoulder = std::max(shoulder, worn->second.shoulder);
    }
  }
  shoulder = shoulder > 0.0f ? shoulder + 0.01f : 0.095f * thick;
  std::array<std::optional<Slung>, 2> slung;
  for (std::size_t hand = 0; hand < slung.size(); ++hand) {
    slung[hand] = SlungIn(character, figure, hand, placed);
  }
  for (const std::string side : {"Left", "Right"}) {
    const Vector3 knee = at(side + "Leg");
    const Vector3 ankle = at(side + "Foot");
    limbs.push_back({at(side + "UpLeg"), knee, 0.09f * thick});
    limbs.push_back({knee, ankle, 0.105f * thick});
    limbs.push_back({ankle, ankle, 0.13f * thick});
    const Vector3 elbow = at(side + "ForeArm");
    const Vector3 wrist = at(side + "Hand");
    const Vector3 fist = wrist + Vector3Normalize(wrist - elbow) * 0.09f;
    // From a little below the joint, which leaves the shoulder to the cloak.
    limbs.push_back(
        {Vector3Lerp(at(side + "Arm"), elbow, 0.2f), elbow, shoulder});
    const Stow& stow = figure.stows[side == "Left" ? 1 : 0];
    // Over the shoulder, an arm goes outside of the cloak.
    if (stow.Climb() > kOver) {
      continue;
    }
    limbs.push_back({elbow, fist, 0.07f * thick});
    if (figure.weapon != 0 && !stow.hung()) {
      limbs.push_back({fist, fist, kGrip});
    }
  }
  return {.left = at("LeftArm"),
          .right = at("RightArm"),
          .neck = neck,
          .hips = hips,
          .floor = figure.position.y,
          .shoulder = shoulder,
          .limbs = std::move(limbs),
          .slung = slung};
}

void Characters::Draw(const Figure& figure, Color color) const {
  alone_.Clear();
  Draw(figure, color, alone_);
  alone_.Send();
  alone_.Draw(shader_);
}

void Characters::Draw(const Figure& figure, Color color, Instances& into,
                      Instances* cells) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Matrix placed = Placed(character, figure);
  // What has come off shrinks to a point, which draws none of it.
  bool right_hand = true;
  bool left_hand = true;
  for (const Loose& loose : figure.loose) {
    const auto piece = character.pieces.find(loose.bone);
    if (piece == character.pieces.end() || loose.regrown) {
      continue;
    }
    for (const int bone : piece->second.bones) {
      character.model.boneMatrices[bone] = kShrunk;
      right_hand = right_hand && bone != character.arms[0].hand;
      left_hand = left_hand && bone != character.arms[1].hand;
    }
  }
  Instances::Look look{.emission = figure.flash * kFlash,
                       .dissolve = figure.dissolve,
                       .rimmed = kRimmed,
                       .wet = figure.wet,
                       .waterline = figure.position.y + figure.soaked,
                       .charred = figure.charred,
                       .matte = figure.monster ? kMatte : 0.0f,
                       .water = figure.water};
  const std::span bones(character.model.boneMatrices,
                        character.model.skeleton.boneCount);
  std::vector<Outfits::Part> parts;
  auto draw = [&](const Model& model, Color tint) {
    parts.emplace_back(&model.meshes[0], tint);
  };
  if (figure.body && (!character.dressed || character.tinted)) {
    draw(character.model, color);
  } else if (figure.body) {
    const Features features =
        figure.features ? *figure.features : FeaturesOf(figures_, figure.id);
    draw(character.model, GetColor(features.skin));
    const auto hair = character.hairs.find(features.hair);
    if (hair != character.hairs.end() &&
        !Covered(character, figure, &Garment::covers_hair)) {
      const auto tucked = character.tucked.find(features.hair);
      draw(tucked != character.tucked.end() &&
                   Covered(character, figure, &Garment::tucks_hair)
               ? tucked->second
               : hair->second.model,
           GetColor(features.hair_color));
    }
  }
  bool body = false;
  bool legs = false;
  const bool hooded = Covered(character, figure, &Garment::covers_hood);
  // Off the arm, it's drawn apart.
  const Garment* shield =
      figure.stows[1].share > 0.0f ? ShieldOf(character, figure) : nullptr;
  for (const uint32_t item : figure.wearing) {
    const auto worn = character.garments.find(item);
    if (worn != character.garments.end() && &worn->second != shield) {
      draw(worn->second.model, worn->second.dyed ? color : WHITE);
      if (worn->second.hood && !hooded) {
        draw(*worn->second.hood, worn->second.dyed ? color : WHITE);
      }
      body = body || worn->second.slot == items::SLOT_BODY;
      legs = legs || worn->second.slot == items::SLOT_LEGS;
    }
  }
  if (figure.body && character.dressed && !character.tinted) {
    for (const auto& [plain, bare] :
         {std::pair{kPlainShirt, !body}, std::pair{kPlainTrousers, !legs}}) {
      const auto worn = character.garments.find(plain);
      if (bare && worn != character.garments.end()) {
        draw(worn->second.model, worn->second.dyed ? color : WHITE);
      }
    }
  }

  if (!parts.empty()) {
    // One on its own takes its tint as it's drawn.
    look.color = parts.size() == 1 ? parts[0].second : WHITE;
    if (parts.size() == 1) {
      parts[0].second = WHITE;
    }
    into.Add(outfits_.Of(parts), bones, placed, look);
  }

  if (shield != nullptr) {
    look.color = shield->dyed ? color : WHITE;
    bones[character.arms[1].lower] = carried_[1];
    into.Add(shield->model.meshes[0], bones, placed, look);
  }
  for (const auto& [hand, there] :
       {std::pair{0uz, right_hand}, std::pair{1uz, left_hand}}) {
    const Weapon* held = HeldIn(hand, figure);
    if (held != nullptr && character.arms[hand].hand >= 0 && there) {
      DrawWeapon(
          *held,
          MatrixMultiply(MatrixMultiply(held->sized, carried_[hand]), placed),
          WHITE, figure.dissolve, true, into);
    }
  }
  DrawLoose(character, figure, color, into);
  if (figure.corrupted && cells != nullptr) {
    AddCells(character, figure, placed, color, *cells);
  }
}

const Mesh& Characters::CellsOf(const Character& character,
                                const Figure& figure) {
  const uint32_t variant = figure.id % kCellVariants;
  auto found = character.cells.find(variant);
  if (found == character.cells.end()) {
    const Mesh& body = character.model.meshes[0];
    const BoundingBox box = GetMeshBoundingBox(body);
    const Vector3 size = Vector3Subtract(box.max, box.min);
    const float pitch =
        PitchFor(character.scale * std::max(size.y, 0.7f * size.z)) /
        character.scale;
    found = character.cells
                .emplace(variant, MeshOf(Infest(body, pitch, variant + 1)))
                .first;
  }
  return found->second;
}

void Characters::AddCells(const Character& character, const Figure& figure,
                          const Matrix& placed, Color color, Instances& cells) {
  if (!figure.body) {
    return;
  }
  const Mesh& mesh = CellsOf(character, figure);
  const Model& whole = character.model;
  cells.Add(mesh, {whole.boneMatrices, whole.skeleton.boneCount}, placed,
            CellLook(figure.id, figure.dissolve, color));
  for (const Loose& loose : figure.loose) {
    const auto piece = character.pieces.find(loose.bone);
    const float dissolve = std::max(figure.dissolve, loose.dissolve);
    if (piece == character.pieces.end() || dissolve >= 1.0f) {
      continue;
    }
    // The other bones shrink to a point, as in Loosened().
    const Vector3 joint = whole.skeleton.bindPose[loose.bone].translation;
    const Matrix apart = MatrixMultiply(
        MatrixTranslate(-joint.x, -joint.y, -joint.z),
        MatrixScale(character.scale, character.scale, character.scale));
    std::vector<Matrix> bones(whole.skeleton.boneCount, kShrunk);
    for (const int bone : piece->second.bones) {
      bones[bone] = apart;
    }
    const Vector3& at = loose.where.at;
    cells.Add(mesh, bones,
              MatrixMultiply(QuaternionToMatrix(loose.where.turn),
                             MatrixTranslate(at.x, at.y, at.z)),
              CellLook(figure.id, dissolve, color));
  }
}

void Characters::DrawLoose(const Character& character, const Figure& figure,
                           Color color, Instances& into) {
  for (const Loose& loose : figure.loose) {
    const auto piece = character.pieces.find(loose.bone);
    const float dissolve = std::max(figure.dissolve, loose.dissolve);
    if (piece == character.pieces.end() || dissolve >= 1.0f) {
      continue;
    }
    const Vector3& at = loose.where.at;
    into.Add(piece->second.model.meshes[0],
             MatrixMultiply(QuaternionToMatrix(loose.where.turn),
                            MatrixTranslate(at.x, at.y, at.z)),
             {.color = color, .dissolve = dissolve});
  }
}

void Characters::DrawGhost(const Figure& figure, Color color,
                           Instances& into) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Matrix placed = Placed(character, figure);
  into.Add(character.model.meshes[0],
           {character.model.boneMatrices, character.model.skeleton.boneCount},
           placed, {.color = color, .emission = kGhostGlow, .rimmed = kRimmed});
  for (std::size_t hand = 0; hand < carried_.size(); ++hand) {
    const Weapon* held = HeldIn(hand, figure);
    if (held != nullptr && character.arms[hand].hand >= 0) {
      DrawWeapon(
          *held,
          MatrixMultiply(MatrixMultiply(held->sized, carried_[hand]), placed),
          color, 0.0f, false, into);
    }
  }
}

namespace {

std::vector<Face> FacesIn(const Model& model, const Matrix& to) {
  std::vector<Face> faces;
  const Mesh& mesh = model.meshes[0];
  const Color tint = model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color;
  const auto vertex = [&](int corner) {
    return mesh.indices != nullptr ? static_cast<int>(mesh.indices[corner])
                                   : corner;
  };
  const auto at = [&](int corner) {
    const float* place = mesh.vertices + 3 * vertex(corner);
    return Vector3Transform({place[0], place[1], place[2]}, to);
  };
  faces.reserve(mesh.triangleCount);
  for (int i = 0; i < mesh.triangleCount; ++i) {
    const unsigned char* color = mesh.colors + 4 * vertex(3 * i);
    faces.push_back(
        {at(3 * i), at(3 * i + 1), at(3 * i + 2),
         ColorTint({color[0], color[1], color[2], color[3]}, tint)});
  }
  return faces;
}

}  // namespace

void Characters::DrawItem(uint32_t item) const {
  const auto held = weapons_.find(item);
  if (held == weapons_.end()) {
    return;
  }
  BoundingBox box = GetModelBoundingBox(held->second.model);
  if (held->second.glow) {
    const BoundingBox gem = GetModelBoundingBox(*held->second.glow);
    box = {Vector3Min(box.min, gem.min), Vector3Max(box.max, gem.max)};
  }
  const float shown = (box.max.y - box.min.y) * held->second.shown;
  const Vector3 middle{(box.min.x + box.max.x) / 2.0f, box.max.y - shown / 2.0f,
                       (box.min.z + box.max.z) / 2.0f};
  const float scale = 1.0f / shown;
  // A long one is a hair's breadth on a tile at its own proportions.
  constexpr float kSlender = 0.2f;
  constexpr float kThickest = 2.0f;
  const float thick = held->second.picture
                          ? 1.0f
                          : std::clamp(kSlender * (box.max.y - box.min.y) /
                                           (box.max.x - box.min.x),
                                       1.0f, kThickest);
  Weapon pictured = held->second;
  if (pictured.picture) {
    pictured.model = *pictured.picture;
    pictured.glow.reset();
  }
  alone_.Clear();
  DrawWeapon(
      pictured,
      MatrixMultiply(
          MatrixMultiply(MatrixTranslate(-middle.x, -middle.y, -middle.z),
                         MatrixScale(scale * thick, scale, scale * thick)),
          MatrixRotateZ(held->second.lean * DEG2RAD)),
      WHITE, 0.0f, false, alone_);
  alone_.Send();
  alone_.Draw(shader_);
}

Characters::ItemFaces Characters::FacesOf(uint32_t item) const {
  if (const auto held = weapons_.find(item); held != weapons_.end()) {
    const Weapon& weapon = held->second;
    ItemFaces faces{.faces = FacesIn(weapon.model, weapon.sized),
                    .light = weapon.light};
    if (weapon.glow) {
      faces.glowing = FacesIn(*weapon.glow, weapon.sized);
    }
    return faces;
  }
  if (!characters_.empty()) {
    const Character& character = characters_.front();
    if (const auto worn = character.garments.find(item);
        worn != character.garments.end()) {
      return {.faces = FacesIn(worn->second.model,
                               MatrixScale(character.scale, character.scale,
                                           character.scale))};
    }
  }
  return {};
}

std::vector<Face> Characters::BodyFaces() const {
  if (characters_.empty()) {
    return {};
  }
  const float scale = characters_.front().scale;
  return FacesIn(characters_.front().model, MatrixScale(scale, scale, scale));
}

void Characters::DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                            float dissolve, bool glows, Instances& into) {
  const auto add = [&](const Model& model, float emission) {
    into.Add(model.meshes[0], at,
             {.color = ColorTint(
                  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color, color),
              .emission = emission,
              .dissolve = dissolve});
  };
  add(weapon.model, 0.0f);
  if (weapon.glow) {
    add(*weapon.glow, glows ? weapon.light : 0.0f);
  }
}

}  // namespace nanommo
