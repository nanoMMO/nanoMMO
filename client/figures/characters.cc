#include "client/figures/characters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <raymath.h>

#include "client/figures/figures.h"
#include "client/figures/rig.h"
#include "client/figures/swords.h"
#include "client/platform/files.h"
#include "client/render/triangles.h"
#include "common/content/figures.h"
#include "common/content/rig.h"

namespace nanommo {

namespace {

// The Linen Shirt and the Cloth Trousers of items.txtpb, which a character
// wears where they have nothing else on.
constexpr uint32_t kPlainShirt = 8;
constexpr uint32_t kPlainTrousers = 9;

// How someone standing still moves a little, `seconds` into standing, each
// in their own time from their seed: they breathe, their weight sways from
// side to side, their arms hang loose, and their head looks about, now and
// then a little further, in degrees.
Bend Idling(float seconds, uint32_t seed) {
  const float phase = static_cast<float>(seed % 997) * 0.37f;
  const float t = seconds + phase;
  const auto wave = [t](float hertz, float offset) {
    return std::sin(2.0f * PI * hertz * t + offset);
  };
  const float breath = wave(0.23f, 0.0f);
  const float sway = 0.6f * wave(0.07f, 1.0f) + 0.4f * wave(0.11f, 2.0f);
  // A look about of slow waves out of step, which now and then add up to a
  // glance well to one side.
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

// The bend scaled down towards none, by a share from 0 to 1.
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

// The middle of the fist, from the wrist: along the fingers, and a little
// towards the palm, in metres.
constexpr Vector3 kFist = {-0.06f, -0.01f, 0.0f};

// The light a blow's flash gives off at its brightest, on top of the sun's,
// and a copy left behind's: enough to bloom.
constexpr float kFlash = 2.5f;
constexpr float kGhostGlow = 1.5f;

// How much of a polearm or a staff the bag's picture shows, from its top, in
// metres.
constexpr float kShownOfLong = 1.3f;

// raylib samples glTF clips 60 times a second, and the last frame is the
// first again, so a loop skips it, and the death stops just before it.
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

// Parts on the body's bones as thick as the build has it, with the chest and
// neck scaled by its girth, the belly and hips by its belly, and the arms and
// legs by its limbs. The head stays as it is.
std::vector<figures::Part> Thickened(std::vector<figures::Part> body,
                                     const rig::Build* build) {
  if (build == nullptr) {
    return body;
  }
  for (figures::Part& part : body) {
    const std::string_view bone = part.bone();
    if (bone == "Head") {
      continue;
    }
    const bool round = bone == "Hips" || bone == "Spine";
    const bool trunk = round || bone.starts_with("Spine") || bone == "Neck";
    float by = trunk ? build->girth() : build->limbs();
    if (round && build->belly() > 0.0f) {
      by = build->belly();
      // As much rounder, front to back, as it's wider.
      if (part.flatten() > 0.0f) {
        part.set_flatten(std::min(1.0f, part.flatten() * std::sqrt(by)));
      }
    }
    if (by <= 0.0f) {
      continue;
    }
    part.set_start_radius(part.start_radius() * by);
    part.set_end_radius(part.end_radius() * by);
    figures::Offset& size = *part.mutable_size();
    size.set_x(size.x() * by);
    size.set_y(size.y() * by);
    size.set_z(size.z() * by);
  }
  return body;
}

// The figures' body, as thick as the build has it.
std::vector<figures::Part> BodyOf(const figures::Figures& figures,
                                  const rig::Build* build) {
  return Thickened(Unfold(figures.body()), build);
}

}  // namespace

std::string ContentFolder() { return AppFolder() + "content"; }

Characters::Characters(const rig::Rig& rig, Shader shader,
                       const figures::Figures& figures)
    : figures_(figures),
      shader_(shader),
      emission_(GetShaderLocation(shader, "emission")) {
  // The hair keeps out of the thickest body, which clears them all.
  float thickest = 1.0f;
  const rig::Build* thick = nullptr;
  for (const rig::Build& build : rig.builds()) {
    if (GirthOf(build) > thickest) {
      thickest = GirthOf(build);
      thick = &build;
    }
  }
  const std::vector<figures::Part> hair_body = BodyOf(figures, thick);
  // The rig as it is, without a build.
  builds_by_id_ = rig.builds_by_id();
  ride_ = rig.ride();
  for (int build = 0; build < std::max(rig.builds_size(), 1); ++build) {
    const std::vector<rig::Joint> joints = Skeleton(rig, build);
    if (joints.empty()) {
      return;
    }
    Character character{.model = RigModel(joints)};
    if (build < rig.builds_size()) {
      character.build = rig.builds(build);
    }
    // The body first, which the death keeps out of the ground.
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
    // A player's swing is a skill, with a move of its own, so it stands
    // without one.
    character.clip_for = {0, 1, 2, 0, 3};
    Ready(character, rig, shader);
    characters_.push_back(character);
  }
}

Characters::Characters(const rig::Rig& rig, const monsters::Body& body,
                       float height, Shader shader)
    : shader_(shader), emission_(GetShaderLocation(shader, "emission")) {
  const std::vector<rig::Joint> joints = Skeleton(rig, 0);
  if (joints.empty() || body.parts().empty()) {
    return;
  }
  Character character{.model = RigModel(joints), .tinted = true};
  // The body first, which the death keeps out of the ground, as a person's.
  const std::vector<figures::Part> parts = Unfold(body.parts());
  nanommo::Dress(character.model, parts, 1.0f, body.blend());
  character.dressed = true;
  character.clips = Bake(rig, character.model, &character.clip_count);
  if (character.clip_count < 4) {
    TraceLog(LOG_WARNING, "the rig doesn't have the legs it needs to move");
    Unload(character);
    return;
  }
  // It strikes with its swing's move, over its stance.
  character.clip_for = {0, 1, 2, 0, 3};
  Ready(character, rig, shader);
  character.scale = height / HeightOf(rig);
  characters_.push_back(character);
}

void Characters::Ready(Character& character, const rig::Rig& rig,
                       Shader shader) {
  for (int i = 0; i < character.model.materialCount; ++i) {
    character.model.materials[i].shader = shader;
  }
  // The footsteps are the first two legs', a person's left and right.
  const std::vector<rig::Leg> legs = Legs(rig);
  character.leans = legs.size() >= 4;
  int left_foot = -1;
  int right_foot = -1;
  for (int i = 0; i < static_cast<int>(character.model.skeleton.boneCount);
       ++i) {
    const std::string_view bone = character.model.skeleton.bones[i].name;
    if (bone == kRightHand) {
      character.hand = i;
    } else if (bone == kLeftHand) {
      character.off_hand = i;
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
  character.joints = FindJoints(character.model);
}

void Characters::Dress(Character& character, const figures::Figures& figures,
                       const std::vector<figures::Part>& body,
                       const std::vector<figures::Part>& hair_body) {
  if (body.empty()) {
    return;
  }
  const float metre = 1.0f / character.scale;
  nanommo::Dress(character.model, body, metre);
  for (int i = 0; i < figures.hairs_size(); ++i) {
    const figures::Hair& style = figures.hairs(i);
    if (style.parts().empty() && !style.has_locks()) {
      continue;
    }
    // Copies of the model, with the hair for their meshes, so they move with
    // its bones.
    Garment hair{.model = character.model};
    hair.model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh)));
    hair.model.meshes[0] =
        style.has_locks()
            ? GrowHair(character.model, hair_body, style.locks(), metre)
            : Parts(character.model, Unfold(style.parts()), metre);
    character.hairs[i] = hair;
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
  }
}

void Characters::Unload(Character& character) {
  for (auto& [id, garment] : character.garments) {
    UnloadMesh(garment.model.meshes[0]);
    MemFree(garment.model.meshes);
  }
  for (auto& [i, hair] : character.hairs) {
    UnloadMesh(hair.model.meshes[0]);
    MemFree(hair.model.meshes);
  }
  UnloadModelAnimations(character.clips, character.clip_count);
  UnloadModel(character.model);
}

void Characters::Hold(uint32_t id, const items::Look& look, Shader shader) {
  if (!Forged(look)) {
    return;
  }
  // A tint makes another item of the same weapon, such as the Ash Blade,
  // while a flask or a bone has its own colours.
  const bool tinted = look.has_tint() &&
                      (look.has_sword() || look.has_polearm() ||
                       look.has_axe() || look.has_mace() || look.has_staff());
  const auto upload = [&](const std::vector<Face>& faces) {
    Triangles triangles;
    for (const Face& face : faces) {
      triangles.Add(face.a, face.b, face.c, face.color);
    }
    Model model = LoadModelFromMesh(triangles.Upload());
    model.materials[0].shader = shader;
    if (tinted) {
      model.materials[0].maps[MATERIAL_MAP_DIFFUSE].color =
          GetColor(look.tint());
    }
    return model;
  };
  const Model weapon = upload(ForgeItem(look));
  BoundingBox box = GetModelBoundingBox(weapon);
  // What glows, a staff's gem, is a model of its own, lit by its glow.
  std::optional<Model> glow;
  if (const std::vector<Face> glowing = ForgeGlow(look); !glowing.empty()) {
    glow = upload(glowing);
    const BoundingBox gem = GetModelBoundingBox(*glow);
    box = {Vector3Min(box.min, gem.min), Vector3Max(box.max, gem.max)};
  }
  const float height = box.max.y - box.min.y;
  const float scale = look.length() / height;
  const Matrix sized = MatrixMultiply(
      MatrixTranslate(0.0f, -(box.min.y + look.grip() * height), 0.0f),
      MatrixScale(scale, scale, scale));
  // The rig's right hand rests with its fingers out to the right, the palm
  // down and the thumb ahead. The fist holds the blade out past the thumb,
  // and raises it away from the fingers, which the stance turns down. A
  // sword leans 20 degrees toward them, and a staff stands upright.
  const float raise = RaiseOf(look) * DEG2RAD;
  const Matrix along =
      MatrixMultiply(MatrixRotateX(90.0f * DEG2RAD), MatrixRotateY(raise));
  const Matrix in_hand =
      MatrixMultiply(along, MatrixTranslate(kFist.x, kFist.y, kFist.z));
  // The left hand is the mirror image of the right, with its fingers out to
  // the left, which raises a blade there the other way.
  const Matrix off_along =
      MatrixMultiply(MatrixRotateX(90.0f * DEG2RAD), MatrixRotateY(-raise));
  const Matrix off_hand =
      MatrixMultiply(off_along, MatrixTranslate(-kFist.x, kFist.y, kFist.z));
  // The blade runs up the middle of the model, from the grip to the top.
  const float middle_x = (box.min.x + box.max.x) / 2.0f;
  const float middle_z = (box.min.z + box.max.z) / 2.0f;
  if (const auto old = weapons_.find(id); old != weapons_.end()) {
    UnloadModel(old->second.model);
    if (old->second.glow) {
      UnloadModel(*old->second.glow);
    }
  }
  weapons_[id] = {
      .model = weapon,
      .glow = glow,
      .light = GlowOf(look),
      .emission = GetShaderLocation(shader, "emission"),
      .grip = MatrixMultiply(sized, in_hand),
      .off_grip = MatrixMultiply(sized, off_hand),
      .hilt = {middle_x, box.min.y + 1.5f * look.grip() * height, middle_z},
      .tip = {middle_x, box.max.y, middle_z},
      .lean = look.has_flask() ? 0.0f : -45.0f,
      .shown = look.has_polearm() || look.has_staff()
                   ? std::min(1.0f, kShownOfLong / look.length())
                   : 1.0f};
}

void Characters::Arm(uint32_t id, const items::Look& look, Shader shader) {
  Hold(id, look, shader);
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
      fight.hit_ms() >= fight.swing_ms()) {
    return;
  }
  const auto move_ms = static_cast<float>(move.keys().rbegin()->at_ms());
  const auto hit_ms = static_cast<float>(fight.hit_ms());
  const auto swing_ms = static_cast<float>(fight.swing_ms());
  // A swing of the weapon lands its blow at its pace of the weapon's, and
  // another move where it would in the monster's swing.
  float move_hit_ms = move_ms * hit_ms / swing_ms;
  if (skill.effect().weapon() && skill.effect().pace() > 0.0f &&
      weapon.hit_ms() > 0) {
    move_hit_ms = std::min(
        skill.effect().pace() * static_cast<float>(weapon.hit_ms()), move_ms);
  }
  swing_ = Swing{.move = move,
                 .move_hit_ms = move_hit_ms,
                 .move_ms = move_ms,
                 .hit_ms = hit_ms,
                 .swing_ms = swing_ms};
}

uint32_t Characters::WeaponOf(const Figure& figure) const {
  return figure.weapon != 0 ? figure.weapon : armed_;
}

const Characters::Weapon* Characters::SecondOf(const Figure& figure) const {
  for (const uint32_t item : figure.wearing) {
    if (const auto held = weapons_.find(item); held != weapons_.end()) {
      return &held->second;
    }
  }
  return nullptr;
}

void Characters::Wear(uint32_t id, const items::Look& look, items::Slot slot) {
  if (look.parts().empty()) {
    return;
  }
  const std::vector<figures::Part> unfolded = Unfold(look.parts());
  for (Character& character : characters_) {
    // As thick as the body under it, which would hide it on a broader build.
    const std::vector<figures::Part> parts =
        Thickened(unfolded, character.build ? &*character.build : nullptr);
    const float metre = 1.0f / character.scale;
    // Copies of the model, with the item's parts for meshes, so they move
    // with its bones.
    Garment garment{
        .model = character.model, .dyed = look.dyed(), .slot = slot};
    garment.model.meshes = static_cast<Mesh*>(MemAlloc(sizeof(Mesh)));
    garment.model.meshes[0] = Parts(character.model, parts, metre);
    character.garments[id] = garment;
  }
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
  // Its clip covers the gait's speed, times how many of its rig's heights it
  // stands, while the server moves it as fast as its kind goes.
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
  // Longer legs take longer strides, which slows the steps of something
  // bigger than its rig, while something faster than its rig's gait steps
  // quicker.
  if (motion == protocol::MOTION_WALK || motion == protocol::MOTION_RUN) {
    time /= Pace(character, motion);
  }
  return {&clip, FrameAt(clip, time, index != protocol::MOTION_DEAD)};
}

std::optional<Gait> Characters::GaitOf(const Figure& figure) const {
  if (characters_.empty() || (figure.to != protocol::MOTION_WALK &&
                              figure.to != protocol::MOTION_RUN)) {
    return std::nullopt;
  }
  const Character& character = For(figure);
  const ModelAnimation& clip = character.clips[character.clip_for[figure.to]];
  // As FrameAt plays it, sixty frames a second, and the last is the first.
  const float frames = static_cast<float>(std::max(clip.keyframeCount - 1, 1));
  return Gait{
      .loops = figure.to_time * 60.0f / frames / Pace(character, figure.to),
      .footfalls = character.footfalls[figure.to]};
}

const Characters::Character& Characters::For(const Figure& figure) const {
  // A player who chose their build has it. An NPC looks the same wherever it
  // stands, so it goes by its kind, and anyone else by their id.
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
  if (figure.riding) {
    const Pose rest =
        PoseFor(character, protocol::MOTION_IDLE, figure.to_time);
    UpdateModelAnimation(character.model, *rest.clip, rest.frame);
    Model seated = character.model;
    Apply(BendAt(ride_, 0.0f), character.joints, 1.0f / character.scale,
          seated);
    return;
  }
  const Pose from = PoseFor(character, figure.from, figure.from_time);
  const Pose to = PoseFor(character, figure.to, figure.to_time);
  // Players share the model's bones, so we pose them right before each draw.
  UpdateModelAnimationEx(character.model, *from.clip, from.frame, *to.clip,
                         to.frame, figure.blend);
  const auto move = moves_.find(figure.to_skill);
  Model model = character.model;
  if (figure.to == protocol::MOTION_SKILL && move != moves_.end()) {
    Apply(BendAt(move->second, figure.to_time * 1000.0f), character.joints,
          1.0f / character.scale, model);
  } else if (figure.to == protocol::MOTION_ATTACK && swing_) {
    // Once a swing, which starts again while it keeps attacking: up to the
    // move's blow by the swing's, and the rest of it by the rest.
    const Swing& swing = *swing_;
    const float into = std::fmod(figure.to_time * 1000.0f, swing.swing_ms);
    const float at =
        into < swing.hit_ms
            ? into * swing.move_hit_ms / swing.hit_ms
            : swing.move_hit_ms + (into - swing.hit_ms) *
                                      (swing.move_ms - swing.move_hit_ms) /
                                      (swing.swing_ms - swing.hit_ms);
    Apply(BendAt(swing.move, at), character.joints, 1.0f / character.scale,
          model);
  } else if (const auto emote = emotes_.find(figure.emote);
             figure.to == protocol::MOTION_IDLE && emote != emotes_.end()) {
    // A new emote starts the clip again, which times its move from its start,
    // and its last key holds until the server ends it, unless it loops.
    const skills::Move& move = emote->second.move();
    float ms = figure.to_time * 1000.0f;
    if (emote->second.ending() == skills::Emote::LOOP) {
      ms = std::fmod(ms, static_cast<float>(move.keys().rbegin()->at_ms()));
    }
    Apply(BendAt(move, ms), character.joints, 1.0f / character.scale, model);
  } else if (const auto held = moves_.find(figure.stance);
             figure.to == protocol::MOTION_IDLE && held != moves_.end() &&
             !held->second.keys().empty()) {
    const float length =
        static_cast<float>(held->second.keys().rbegin()->at_ms());
    Apply(BendAt(held->second, length > 0.0f
                                   ? std::fmod(figure.to_time * 1000.0f, length)
                                   : 0.0f),
          character.joints, 1.0f / character.scale, model);
  } else if (figure.to == protocol::MOTION_IDLE ||
             figure.from == protocol::MOTION_IDLE) {
    // Standing still, or easing in or out of it, they move a little.
    const bool standing = figure.to == protocol::MOTION_IDLE;
    const float share = standing ? figure.blend : 1.0f - figure.blend;
    const float seconds = standing ? figure.to_time : figure.from_time;
    Apply(Partly(Idling(seconds, figure.id), share), character.joints,
          1.0f / character.scale, model);
  }
}

// Turned, then tipped over towards its lean's way, about its feet, and up
// off the ground by its lift.
Matrix Characters::Placed(const Character& character, const Figure& figure) {
  const float scale = character.scale;
  const Vector3 across{std::cos(figure.lean_yaw), 0.0f,
                       -std::sin(figure.lean_yaw)};
  return MatrixMultiply(
      MatrixMultiply(
          MatrixMultiply(
              MatrixMultiply(
                  MatrixScale(scale, scale, scale),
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
  const auto held = weapons_.find(WeaponOf(figure));
  if (characters_.empty() || held == weapons_.end()) {
    return std::nullopt;
  }
  const Character& character = For(figure);
  if (character.hand < 0) {
    return std::nullopt;
  }
  PoseAs(character, figure);
  const Matrix world =
      MatrixMultiply(InHand(character, character.hand, held->second.grip),
                     Placed(character, figure));
  return std::pair{Vector3Transform(held->second.hilt, world),
                   Vector3Transform(held->second.tip, world)};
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
  std::vector<Limb> limbs = {{at("Hips"), at("Neck"), 0.13f}};
  for (const std::string side : {"Left", "Right"}) {
    limbs.push_back({at(side + "UpLeg"), at(side + "Leg"), 0.1f});
    limbs.push_back({at(side + "Leg"), at(side + "Foot"), 0.08f});
    limbs.push_back({at(side + "Arm"), at(side + "ForeArm"), 0.09f});
    limbs.push_back({at(side + "ForeArm"), at(side + "Hand"), 0.08f});
  }
  return {at("LeftArm"), at("RightArm"),    at("Neck"),
          at("Hips"),    figure.position.y, limbs};
}

void Characters::Draw(const Figure& figure, Color color) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Matrix placed = Placed(character, figure);
  // A blow just landed lights it up.
  const float flash = figure.flash * kFlash;
  SetShaderValue(shader_, emission_, &flash, SHADER_UNIFORM_FLOAT);
  // Each at the figure's place, its turn and its scale.
  auto draw = [&](Model model, Color tint) {
    model.transform = MatrixMultiply(model.transform, placed);
    DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
  };
  if (figure.body && (!character.dressed || character.tinted)) {
    draw(character.model, color);
  } else if (figure.body) {
    const Features features =
        figure.features ? *figure.features : FeaturesOf(figures_, figure.id);
    draw(character.model, GetColor(features.skin));
    const auto hair = character.hairs.find(features.hair);
    if (hair != character.hairs.end()) {
      draw(hair->second.model, GetColor(features.hair_color));
    }
  }
  // What it wears has colours of its own, over the figure's, or takes on
  // the colour it's given.
  bool body = false;
  bool legs = false;
  for (const uint32_t item : figure.wearing) {
    const auto worn = character.garments.find(item);
    if (worn != character.garments.end()) {
      draw(worn->second.model, worn->second.dyed ? color : WHITE);
      body = body || worn->second.slot == items::SLOT_BODY;
      legs = legs || worn->second.slot == items::SLOT_LEGS;
    }
  }
  // A player or an NPC with nothing on their body or legs wears a plain shirt
  // in their colour and plain trousers.
  if (figure.body && character.dressed && !character.tinted) {
    for (const auto& [plain, bare] :
         {std::pair{kPlainShirt, !body}, std::pair{kPlainTrousers, !legs}}) {
      const auto worn = character.garments.find(plain);
      if (bare && worn != character.garments.end()) {
        draw(worn->second.model, worn->second.dyed ? color : WHITE);
      }
    }
  }

  // A weapon is drawn in the hand, by its bone, held with the grip.
  auto hold = [&](const Weapon& item, int hand, const Matrix& grip) {
    DrawWeapon(item, MatrixMultiply(InHand(character, hand, grip), placed),
               WHITE, true);
  };
  const auto held = weapons_.find(WeaponOf(figure));
  if (held != weapons_.end() && character.hand >= 0) {
    hold(held->second, character.hand, held->second.grip);
  }
  // A second weapon, worn in the off hand, is held in the left.
  const Weapon* second = SecondOf(figure);
  if (second != nullptr && character.off_hand >= 0) {
    hold(*second, character.off_hand, second->off_grip);
  }
  constexpr float kNone = 0.0f;
  SetShaderValue(shader_, emission_, &kNone, SHADER_UNIFORM_FLOAT);
}

// The body alone, in the colour, its weapon too, lit so that it glows.
void Characters::DrawGhost(const Figure& figure, Color color) const {
  const Character& character = For(figure);
  PoseAs(character, figure);
  const Matrix placed = Placed(character, figure);
  SetShaderValue(shader_, emission_, &kGhostGlow, SHADER_UNIFORM_FLOAT);
  Model body = character.model;
  body.transform = MatrixMultiply(body.transform, placed);
  DrawModel(body, {0.0f, 0.0f, 0.0f}, 1.0f, color);
  const auto held = weapons_.find(WeaponOf(figure));
  if (held != weapons_.end() && character.hand >= 0) {
    DrawWeapon(
        held->second,
        MatrixMultiply(InHand(character, character.hand, held->second.grip),
                       placed),
        color, false);
  }
  const Weapon* second = SecondOf(figure);
  if (second != nullptr && character.off_hand >= 0) {
    DrawWeapon(
        *second,
        MatrixMultiply(InHand(character, character.off_hand, second->off_grip),
                       placed),
        color, false);
  }
  constexpr float kNone = 0.0f;
  SetShaderValue(shader_, emission_, &kNone, SHADER_UNIFORM_FLOAT);
}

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
  // A long polearm or staff shows its top, its head and the shaft under
  // it, which would be a thin line drawn whole.
  const float shown = (box.max.y - box.min.y) * held->second.shown;
  const Vector3 middle{(box.min.x + box.max.x) / 2.0f, box.max.y - shown / 2.0f,
                       (box.min.z + box.max.z) / 2.0f};
  const float scale = 1.0f / shown;
  DrawWeapon(held->second,
             MatrixMultiply(MatrixMultiply(MatrixTranslate(-middle.x, -middle.y,
                                                           -middle.z),
                                           MatrixScale(scale, scale, scale)),
                            MatrixRotateZ(held->second.lean * DEG2RAD)),
             WHITE, false);
}

void Characters::DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                            bool glows) {
  Model model = weapon.model;
  model.transform = at;
  DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, color);
  if (!weapon.glow) {
    return;
  }
  // A gem glows in its colour, past white into the bloom, while a copy left
  // behind is drawn in its colour alone, and the bag's picture, which has no
  // bloom to spread the light, draws it lit as the rest.
  Model gem = *weapon.glow;
  gem.transform = at;
  const Shader shader = gem.materials[0].shader;
  if (glows) {
    SetShaderValue(shader, weapon.emission, &weapon.light,
                   SHADER_UNIFORM_FLOAT);
  }
  DrawModel(gem, {0.0f, 0.0f, 0.0f}, 1.0f, color);
  if (glows) {
    constexpr float kNone = 0.0f;
    SetShaderValue(shader, weapon.emission, &kNone, SHADER_UNIFORM_FLOAT);
  }
}

}  // namespace nanommo
