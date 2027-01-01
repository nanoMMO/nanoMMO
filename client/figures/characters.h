#ifndef NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
#define NANOMMO_CLIENT_FIGURES_CHARACTERS_H_

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/fingers.h"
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
#include "common/content/figures.h"
#include "common/content/figures.pb.h"
#include "common/content/items.pb.h"
#include "common/content/made.h"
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
  /// of `floats`, and lets it hang loose with a weight of `treads`.
  float surface = 0.0f;
  float floats = 0.0f;
  float treads = 0.0f;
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

  /// Half of its width and length, in meters.
  Vector2 half() const { return half_; }

  /// The color of most of a monster's body, without its tint.
  Color coat() const { return coat_; }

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

  /// Takes the clothes of an item, whose meshes are built when a figure first
  /// wears them.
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
  void LearnMade(std::shared_ptr<const MadeSkills> made) {
    made_ = std::move(made);
  }

  void LearnEmote(const skills::Emote& emote);

  /// Dyed clothes take the color, and so does a monster.
  void Draw(const Figure& figure, Color color) const;

  /// Grows the next hairstyle that nobody has shown yet. False if there's none
  /// left.
  bool GrowNext() const;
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
  /// What the items file says about clothes.
  struct Cut {
    items::Look look;
    items::Slot slot = items::SLOT_NONE;
  };

  /// Clothes that fit one character, with models that share its bones.
  struct Garment {
    const Cut* cut = nullptr;
    Model model{};
    Rear rear;
    /// In meters, how far it stands off a shoulder's joint. 0 when it leaves
    /// the shoulder bare.
    float shoulder = 0.0f;
    /// Left out under an item that covers it.
    std::optional<Model> hood;
    Rear hood_rear;
  };

  /// A hand, how many straps lie under its strap, and the garments under them.
  struct StrapKey {
    std::size_t hand = 0;
    int layer = 0;
    std::vector<const Garment*> over;

    auto operator<=>(const StrapKey&) const = default;
  };

  struct Hair {
    Mesh mesh{};
    Rear rear;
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

  static constexpr std::size_t kMotions = protocol::Motion_ARRAYSIZE;

  struct Character {
    Model model;
    bool dressed = false;
    HeadShape head;
    std::optional<rig::Build> build;
    bool tinted = false;
    bool bone = false;
    /// By style and way of Lit(), grown when first drawn.
    mutable std::map<std::pair<int, uint32_t>, Hair> hairs;
    /// Those with locks as they are under an item with `tucks_hair`.
    mutable std::map<std::pair<int, uint32_t>, Hair> tucked;
    /// Built when first drawn.
    mutable std::map<FacePick, Mesh> faces;
    /// By item, built when first worn.
    mutable std::map<uint32_t, Garment> garments;
    ModelAnimation* clips = nullptr;
    int clip_count = 0;
    /// By motion, as the two below.
    std::array<int, kMotions> clip_for{};
    std::array<std::array<float, 2>, kMotions> footfalls{};
    float scale = 1.0f;
    bool leans = false;
    /// In m/s, with 0 for the rig's speed.
    float walk_speed = 0.0f;
    float run_speed = 0.0f;
    float walks_at = 0.0f;
    float runs_at = 0.0f;
    /// The right one, and the left.
    std::array<ArmBones, 2> arms;
    std::array<HandBones, 2> hands;
    int chest = -1;
    Rear rear;
    Joints joints{};
    Rigging rigging;
    /// Of the gaits by motion, Gait.armed for the right hand and the left.
    std::array<std::optional<std::array<RiggedMove, 2>>, kMotions> armed;
    Idles idles;
    std::optional<Leaps> leaps;
    std::optional<Flight> flight;
    FeatheredWings wings;
    std::optional<Darting> dash;
    /// By the bone each comes off at.
    std::map<int, Piece> pieces;
    /// Corruption cells by variant, built when first drawn.
    mutable std::map<uint32_t, Mesh> cells;
    /// The straps of weapons over what is worn, by side and the straps under
    /// it, made when first drawn.
    mutable std::map<StrapKey, Mesh> straps;
    /// Moves of skills with tracks of the hands, built when first played.
    mutable std::map<uint32_t, RiggedMove> grips;
  };

  struct Pose {
    const ModelAnimation* clip;
    float frame;
  };

  static void Ready(Character& character, const rig::Rig& rig);

  static void Dress(Character& character, const figures::Figures& figures,
                    const std::vector<figures::Part>& body);

  /// Null for a style without hair. The light on it differs by `id`.
  const Hair* HairOf(const Character& character, int style, uint32_t id,
                     bool tucked = false) const;

  /// Null for a face without eyes and a mouth.
  const Mesh* FaceOn(const Character& character, const FacePick& pick) const;

  static Garment Tailored(const Character& character, const Cut& cut);

  /// Null for an item that isn't worn on the body.
  const Garment* GarmentOf(const Character& character, uint32_t item) const;

  /// What the figure has on, with plain clothes where it wears none.
  std::vector<const Garment*> WornBy(const Character& character,
                                     const Figure& figure) const;

  /// Null without a weapon that the hand hangs on the back.
  const Mesh* StrapOf(const Character& character, const Figure& figure,
                      std::size_t hand,
                      const std::vector<const Garment*>& worn) const;

  static void Unload(Character& character);

  /// How much slower than its clip a gait plays.
  static float Pace(const Character& character, protocol::Motion motion);
  static Pose PoseFor(const Character& character, protocol::Motion motion,
                      float time);

  void PoseAs(const Character& character, const Figure& figure) const;

  void PoseBody(const Character& character, const Figure& figure) const;

  /// Turns the right hand back along its forearm, as the stance has it bent
  /// for a blade that points ahead.
  static void RestHand(const Character& character, float share);

  /// Has a weapon that stays drawn point down ahead of the feet, unless it is
  /// upright.
  void LowerWeapon(const Character& character, const Figure& figure,
                   float share) const;

  /// How far the right hand is without a weapon, [0, 1].
  float Bare(const Figure& figure) const;

  /// Closes the hands round what they hold.
  void CurlFingers(const Character& character, const Figure& figure,
                   float both) const;

  /// Adds what a gait does with the weapons in the hands.
  void PoseArmed(const Character& character, const Figure& figure,
                 protocol::Motion motion, const Pose& gait, float share) const;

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

  /// Puts the free left hand on the haft of what the right one swings. Returns
  /// how much it holds it, from 0 to 1.
  float HoldWithBoth(const Character& character, const Figure& figure) const;

  /// Share of the left hand on it in a motion, from 0 to 1.
  float WithBoth(const Figure& figure, protocol::Motion motion, uint32_t skill,
                 uint32_t stance, uint32_t emote) const;

  std::optional<Slung> SlungIn(const Character& character, const Figure& figure,
                               std::size_t hand, const Matrix& placed) const;

  Rear RearUnder(const Character& character, const Figure& figure) const;

  /// Whether an item that the figure wears has `covers`, such as
  /// &items::Look::covers_hair.
  bool Covered(const Figure& figure, bool (items::Look::*covers)() const) const;

  static float ShoulderOf(const Character& character, const Mesh& mesh);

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

  /// From a shield's space to the model's.
  static Matrix OnForearm(const Character& character, const ArmBones& arm);
  static Matrix InHand(const Character& character, int hand_bone,
                       const Matrix& grip);

  struct Weapon {
    Model model;
    /// A staff's gem, with its brightness for the shader's emission.
    std::optional<Model> glow;
    /// What its picture shows in the model's place.
    std::optional<Model> picture;
    /// Leather around it while it hangs on the back, in meters from its grip.
    std::optional<Mesh> bands;
    float light = 0.0f;
    /// From the model's units to meters from its grip, and from there to
    /// each of the hands.
    Matrix sized;
    std::array<Matrix, 2> grips;
    Sling sling;
    /// Where the left hand holds it as well, in meters from the grip.
    std::optional<float> second;
    /// In the model's units.
    Vector3 hilt;
    Vector3 tip;
    float lean;
    float shown = 1.0f;
  };

  static void Unload(const Weapon& weapon);

  /// `glows` lights the gem and shows wear, as in the world and not in a
  /// picture.
  static void DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                         float dissolve, bool glows, Instances& into);

  /// What has come off the figure, each where it lies.
  static void DrawLoose(const Character& character, const Figure& figure,
                        Color color, Instances& into);

  /// In the pose of the last PoseAs(). Cells on a detached piece lie with it.
  static const Mesh& CellsOf(const Character& character, const Figure& figure);
  static void AddCells(const Character& character, const Figure& figure,
                       const Matrix& placed, Instances& cells);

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
  /// Of the thickest build, for the hair to grow around.
  std::vector<figures::Part> hair_body_;
  uint32_t builds_by_id_ = 0;
  std::vector<Character> characters_;
  float height_ = 0.0f;
  Vector2 half_{0.3f, 0.3f};
  Color coat_ = WHITE;
  mutable Outfits outfits_;
  /// Of the figure posed last, from its space to the model's.
  mutable std::array<Matrix, 2> carried_{};
  std::map<uint32_t, Weapon> weapons_;
  std::map<uint32_t, Cut> cuts_;
  /// Skills that swing the weapon, without a path for the left hand.
  std::set<uint32_t> swings_;
  uint32_t armed_ = 0;
  std::optional<Swing> swing_;
  /// nullptr for a skill without one.
  const skills::Move* MoveOf(uint32_t skill) const;

  std::map<uint32_t, skills::Move> moves_;
  std::shared_ptr<const MadeSkills> made_;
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
