#ifndef NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
#define NANOMMO_CLIENT_FIGURES_CHARACTERS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/head.h"
#include "client/figures/idles.h"
#include "client/figures/moves.h"
#include "client/figures/outfits.h"
#include "client/figures/rigged.h"
#include "client/figures/slings.h"
#include "client/figures/wings.h"
#include "client/physics/physics.h"
#include "client/render/instances.h"
#include "client/render/triangles.h"
#include "client/sound/soundscape.h"
#include "common/content/figures.pb.h"
#include "common/content/items.pb.h"
#include "common/content/monsters.pb.h"
#include "common/content/rig.pb.h"
#include "common/content/skills.pb.h"

namespace nanommo {

std::string ContentFolder();

struct Limb {
  Vector3 from;
  Vector3 to;
  float radius;
};

struct Torso {
  Vector3 left;
  Vector3 right;
  Vector3 neck;
  Vector3 hips;
  float floor = 0.0f;
  /// In meters, from a shoulder's joint out.
  float shoulder = 0.095f;
  std::vector<Limb> limbs;
  std::optional<Limb> mount;
  /// Height of the water around a swimmer, which carries a cloak with a weight
  /// of `floats`.
  float surface = 0.0f;
  float floats = 0.0f;
  /// Over the cloak, by the hand that takes it.
  std::array<std::optional<Slung>, 2> slung;
};

class Characters {
 public:
  /// The players and NPCs, one character for each build of the rig.
  Characters(const rig::Rig& rig, Shader shader,
             const figures::Figures& figures);

  /// A kind of monster on its rig, drawn in the tint it's given.
  Characters(const rig::Rig& rig, const monsters::Body& body, float height,
             Shader shader);
  ~Characters();

  Characters(const Characters&) = delete;
  Characters& operator=(const Characters&) = delete;

  std::size_t size() const { return characters_.size(); }

  /// Of a kind of monster, in meters.
  float height() const { return height_; }

  bool winged() const {
    return !characters_.empty() && !characters_.front().wings.empty();
  }

  void Hold(uint32_t id, const items::Look& look);

  /// For figures without a weapon, such as a monster.
  void Arm(uint32_t id, const items::Look& look);

  /// In m/s, for the strides to keep up with.
  void MoveAt(float walk, float run);

  /// Lands the move's blow at the moment the fight has.
  void SwingWith(const skills::Skill& skill, const monsters::Fight& fight,
                 const items::Weapon& weapon);

  void Wear(uint32_t id, const items::Look& look,
            items::Slot slot = items::SLOT_NONE);

  /// Has the body's pieces ready to come off.
  void Loosen(const monsters::Body& body);

  /// A bone by its joint's name, or -1.
  int BoneOf(std::string_view joint) const;

  /// The corners of what comes off at a bone, in meters from its joint and
  /// unturned. None for a bone that no piece comes off at.
  std::vector<Vector3> CornersOf(int bone) const;

  /// The color of most of it.
  Color ShadeOf(int bone) const;

  /// Where a bone's joint is in the world, as Draw poses the figure.
  Placing BoneAt(const Figure& figure, int bone) const;

  void Learn(uint32_t skill, const skills::Look& look);

  void LearnEmote(const skills::Emote& emote);

  /// Dyed clothes take the color, and so does a monster.
  void Draw(const Figure& figure, Color color) const;
  /// Poses the figure and adds its meshes, to draw with others. `cells` gets
  /// those of a corrupted figure, for cells_instanced.vert.
  void Draw(const Figure& figure, Color color, Instances& into,
            Instances* cells = nullptr) const;

  /// One of the copies a fast move leaves, for blending.
  void DrawGhost(const Figure& figure, Color color, Instances& into) const;

  void DrawItem(uint32_t item) const;

  /// In meters at rest, with colors as drawn. Empty for an unknown item.
  struct ItemFaces {
    std::vector<Face> faces;
    /// Drawn with `light` as their emission.
    std::vector<Face> glowing;
    float light = 0.0f;
  };
  ItemFaces FacesOf(uint32_t item) const;

  /// Of the body alone.
  std::vector<Face> BodyFaces() const;

  /// From the hilt to the tip in the world.
  std::optional<std::pair<Vector3, Vector3>> Blade(const Figure& figure) const;

  Torso TorsoOf(const Figure& figure) const;

  /// std::nullopt while the figure neither walks nor runs.
  std::optional<Gait> GaitOf(const Figure& figure) const;

 private:
  /// A model that shares the character's bones, such as the hair.
  struct Garment {
    Model model;
    bool dyed = false;
    items::Slot slot = items::SLOT_NONE;
    Rear rear;
    bool cloak = false;
    /// In meters, how far it stands off a shoulder's joint. 0 when it leaves
    /// the shoulder bare.
    float shoulder = 0.0f;
    bool covers_hair = false;
    bool tucks_hair = false;
    bool covers_hood = false;
    /// Left out under an item that covers it.
    std::optional<Model> hood;
    Rear hood_rear;
    Plate plate;
  };

  /// A part that comes off at a bone, with the bones that go with it.
  struct Piece {
    Model model;
    std::vector<int> bones;
  };

  /// The moves of rig::Leaps. `up` has those from a stand and from a run, each
  /// also mirrored.
  struct Leaps {
    std::array<std::array<RiggedMove, 2>, 2> up;
    RiggedMove fall;
    RiggedMove land;
  };

  /// The moves of rig::Flight.
  struct Flight {
    RiggedMove glide;
    RiggedMove sink;
    RiggedMove beat;
    float beat_ms = 0.0f;
  };

  /// The move of rig::Rig.dash, with the times of its last two keys.
  struct Darting {
    RiggedMove move;
    float held_ms = 0.0f;
    float ends_ms = 0.0f;
  };

  struct Character {
    Model model;
    bool dressed = false;
    HeadShape head;
    std::optional<rig::Build> build;
    bool tinted = false;
    std::map<int, Garment> hairs;
    /// The hairs with locks as they are under an item with `tucks_hair`.
    std::map<int, Model> tucked;
    std::map<uint32_t, Garment> garments;
    ModelAnimation* clips = nullptr;
    int clip_count = 0;
    std::array<int, 5> clip_for{};
    std::array<std::array<float, 2>, 5> footfalls{};
    float scale = 1.0f;
    bool leans = false;
    /// In m/s, with 0 for the rig's own speed.
    float walk_speed = 0.0f;
    float run_speed = 0.0f;
    float walks_at = 0.0f;
    float runs_at = 0.0f;
    /// The right one, and the left.
    std::array<ArmBones, 2> arms;
    int chest = -1;
    Rear rear;
    Joints joints{};
    Rigging rigging;
    Idles idles;
    std::optional<Leaps> leaps;
    std::optional<Flight> flight;
    FeatheredWings wings;
    std::optional<Darting> dash;
    /// By the bone each comes off at.
    std::map<int, Piece> pieces;
    /// Corruption cells by variant, built when first drawn.
    mutable std::map<uint32_t, Mesh> cells;
  };

  struct Pose {
    const ModelAnimation* clip;
    float frame;
  };

  static void Ready(Character& character, const rig::Rig& rig);

  static void Dress(Character& character, const figures::Figures& figures,
                    const std::vector<figures::Part>& body,
                    const std::vector<figures::Part>& hair_body);

  static void Unload(Character& character);

  /// How much slower than its clip a gait plays.
  static float Pace(const Character& character, protocol::Motion motion);
  static Pose PoseFor(const Character& character, protocol::Motion motion,
                      float time);

  void PoseAs(const Character& character, const Figure& figure) const;

  void PoseBody(const Character& character, const Figure& figure) const;

  struct Swing;
  static PlayedMove SwingAt(const Swing& swing, const Figure& figure);

  /// Adds the swing or the skill of a monster to the current pose.
  void PoseFight(const Character& character, const Figure& figure) const;

  /// Adds what an idle figure does to the current pose, without the matrices.
  /// `leaving` is for the figure's `from`. One that comes has its moves by
  /// `moved` from the start.
  void PoseIdle(const Character& character, const Figure& figure, bool leaving,
                float share, float moved = 1.0f) const;

  /// Puts what the hands hold in them, on the back or on its way there, along
  /// with the arms.
  void Carry(const Character& character, const Figure& figure) const;

  std::optional<Slung> SlungIn(const Character& character, const Figure& figure,
                               std::size_t hand, const Matrix& placed) const;

  static Rear RearUnder(const Character& character, const Figure& figure);

  /// Whether an item that the figure wears has `covers`, such as
  /// &Garment::covers_hair.
  static bool Covered(const Character& character, const Figure& figure,
                      bool Garment::*covers);

  static float ShoulderOf(const Character& character, const Mesh& mesh);

  static const Garment* ShieldOf(const Character& character,
                                 const Figure& figure);

  /// Weight of the swimming pose. 0 for a rig without the moves.
  float Afloat(const Figure& figure) const;

  Bend SwimmingBend(const Figure& figure) const;
  /// Weight of the pose in the air. 0 for a rig without leaps.
  static float Airborne(const Character& character, const Figure& figure);
  /// Weight of the pose of a dash. 0 for a rig without one.
  static float Dashes(const Character& character, const Figure& figure);
  /// Adds the pose in the air, or the give of a landing.
  /// Opens the wings, which the clips have folded.
  static void Spread(const Character& character, const Figure& figure);
  static void PoseLeap(const Character& character, const Figure& figure,
                       float airborne);

  Matrix Placed(const Character& character, const Figure& figure) const;

  static Matrix InHand(const Character& character, int hand_bone,
                       const Matrix& grip);

  struct Weapon {
    Model model;
    /// A staff's gem, with its brightness for the shader's emission.
    std::optional<Model> glow;
    /// What its picture shows in the model's place.
    std::optional<Model> picture;
    float light = 0.0f;
    /// From the model's own units to meters from its grip, and from there to
    /// each of the hands.
    Matrix sized;
    std::array<Matrix, 2> grips;
    Sling sling;
    /// In the model's own units.
    Vector3 hilt;
    Vector3 tip;
    float lean;
    float shown = 1.0f;
  };

  static void DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                         float dissolve, bool glows, Instances& into);

  /// What has come off the figure, each where it lies.
  static void DrawLoose(const Character& character, const Figure& figure,
                        Color color, Instances& into);

  /// In the pose of the last PoseAs(). Cells on a detached piece lie with it.
  static const Mesh& CellsOf(const Character& character, const Figure& figure);
  static void AddCells(const Character& character, const Figure& figure,
                       const Matrix& placed, Color color, Instances& cells);

  const Character& For(const Figure& figure) const;

  uint32_t WeaponOf(const Figure& figure) const;

  const Weapon* SecondOf(const Figure& figure) const;

  /// What the right hand has, or the left.
  const Weapon* HeldIn(std::size_t hand, const Figure& figure) const;

  struct Swing {
    /// Variants, each followed by its mirror image where the hands are empty.
    std::vector<RiggedMove> moves;
    /// Moves per variant.
    std::size_t sides = 1;
    float move_hit_ms = 0.0f;
    float move_ms = 0.0f;
    float hit_ms = 0.0f;
    float swing_ms = 0.0f;
    /// For the skills of the monster, by Figure.to_skill less one.
    std::vector<RiggedMove> casts;
  };

  /// What the weapon in the right hand is to reach.
  std::optional<Mark> MarkOf(const Character& character,
                             const Figure& figure) const;

  figures::Figures figures_;
  uint32_t builds_by_id_ = 0;
  std::vector<Character> characters_;
  float height_ = 0.0f;
  mutable Outfits outfits_;
  /// Of the figure posed last, from its own space to the model's.
  mutable std::array<Matrix, 2> carried_{};
  std::map<uint32_t, Weapon> weapons_;
  uint32_t armed_ = 0;
  std::optional<Swing> swing_;
  std::map<uint32_t, skills::Move> moves_;
  std::map<uint32_t, skills::Emote> emotes_;
  skills::Move ride_;
  skills::Move tread_;
  skills::Move swim_;
  skills::Move crawl_;
  skills::Move dive_;
  Shader shader_;
  static constexpr uint32_t kCellVariants = 3;
  /// For what is drawn at once.
  mutable Instances alone_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
