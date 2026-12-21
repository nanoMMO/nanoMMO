#ifndef NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
#define NANOMMO_CLIENT_FIGURES_CHARACTERS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/moves.h"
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
  std::vector<Limb> limbs;
};

class Characters {
 public:
  /// People: one for each of the rig's builds, with its motions, in the
  /// figures' body, and each player in their own skin and hair.
  Characters(const rig::Rig& rig, Shader shader,
             const figures::Figures& figures);

  /// A kind of monster, as its body stands on its rig, the players' or one of
  /// its own, with the rig's motions, as tall as the height, and drawn in the
  /// tint it's given over its parts' own.
  Characters(const rig::Rig& rig, const monsters::Body& body, float height,
             Shader shader);
  ~Characters();

  Characters(const Characters&) = delete;
  Characters& operator=(const Characters&) = delete;

  std::size_t size() const { return characters_.size(); }

  /// Loads the item's model, to draw in the hand of each figure that holds
  /// the item.
  void Hold(uint32_t id, const items::Look& look, Shader shader);

  /// Loads the item's model, as Hold does, for each figure to hold that holds
  /// nothing of its own, such as a monster.
  void Arm(uint32_t id, const items::Look& look, Shader shader);

  /// The speeds the server moves the figures at as they walk and run, in m/s,
  /// which their strides keep up with. Without them, the rig's walk and run
  /// speeds, scaled by the height.
  void MoveAt(float walk, float run);

  /// Plays the skill's move as each figure attacks, once a swing of the
  /// fight's, with the move's blow, where a player's would land with the
  /// weapon, on the fight's.
  void SwingWith(const skills::Skill& skill, const monsters::Fight& fight,
                 const items::Weapon& weapon);

  /// Makes the item's parts, for each character to draw on the players who
  /// wear it, in the slot it's worn in.
  void Wear(uint32_t id, const items::Look& look,
            items::Slot slot = items::SLOT_NONE);

  /// Keeps the skill's move, for the players who use it.
  void Learn(uint32_t skill, const skills::Look& look);

  /// Keeps the emote's move, for the players who strike it as they stand.
  void LearnEmote(const skills::Emote& emote);

  /// Draws the figure, posed, with what it wears and its weapon, a model in
  /// the colour, and a player's figure in their skin, with their hair, and
  /// what's dyed in the colour.
  void Draw(const Figure& figure, Color color) const;

  /// The figure as it was, see-through and lit in the colour, one of the
  /// copies a fast move leaves behind it. Drawn after
  /// what's solid, as it doesn't hide what's behind it.
  void DrawGhost(const Figure& figure, Color color) const;

  void DrawItem(uint32_t item) const;

  /// Where the figure's blade is, in the world, from the hilt to the tip, as
  /// it's posed: none, if it holds nothing.
  std::optional<std::pair<Vector3, Vector3>> Blade(const Figure& figure) const;

  Torso TorsoOf(const Figure& figure) const;

  /// Where the figure is in its walk or run: none, if it's doing neither.
  std::optional<Gait> GaitOf(const Figure& figure) const;

 private:
  /// Something over the figure, such as the hair or what it wears, as a model
  /// that shares the character's bones.
  struct Garment {
    Model model;
    /// Drawn in the player's colour, rather than its own.
    bool dyed = false;
    items::Slot slot = items::SLOT_NONE;
  };

  struct Character {
    Model model;
    bool dressed = false;
    /// The build it was made in, which its garments thicken by.
    std::optional<rig::Build> build;
    /// Drawn in the colour it's given, over its parts' own, as a monster is,
    /// in place of a player's skin and hair.
    bool tinted = false;
    /// Each way to wear the hair, by its place in the figures' list, but
    /// bald.
    std::map<int, Garment> hairs;
    /// What it can wear, by the item's id.
    std::map<uint32_t, Garment> garments;
    ModelAnimation* clips = nullptr;
    int clip_count = 0;
    std::array<int, 5> clip_for{};
    /// Where the first two legs' feet come down in the motions' clips.
    std::array<std::array<float, 2>, 5> footfalls{};
    float scale = 1.0f;
    bool leans = false;
    /// How fast the rig's walk and run go, and how fast the server moves the
    /// figure as it walks and runs, in m/s. A 0 is as fast as the rig's gait,
    /// scaled by the figure's height.
    float walk_speed = 0.0f;
    float run_speed = 0.0f;
    float walks_at = 0.0f;
    float runs_at = 0.0f;
    int hand = -1;
    /// The left hand, which holds a second weapon, worn in the off hand.
    int off_hand = -1;
    /// The bones the moves turn.
    Joints joints{};
  };

  struct Pose {
    const ModelAnimation* clip;
    float frame;
  };

  /// Finds the character's hand, the feet of its rig's first two legs, its
  /// joints and where its feet come down, and draws it with the shader.
  static void Ready(Character& character, const rig::Rig& rig, Shader shader);

  /// Puts the body on the character, and each way to wear the
  /// hair, which keeps out of the hair's body.
  static void Dress(Character& character, const figures::Figures& figures,
                    const std::vector<figures::Part>& body,
                    const std::vector<figures::Part>& hair_body);

  /// Frees what the character's model, clips and garments hold.
  static void Unload(Character& character);

  /// How much slower its walk and run clips play than as they were made,
  /// such as when its legs are longer, or faster, when it moves faster than
  /// the rig's gait, which keeps its feet still on the ground.
  static float Pace(const Character& character, protocol::Motion motion);
  static Pose PoseFor(const Character& character, protocol::Motion motion,
                      float time);

  /// Poses the character's bones as the figure is: its clips, blended, and
  /// the move of the skill it's using.
  void PoseAs(const Character& character, const Figure& figure) const;

  /// Where the figure stands, turned and at its scale.
  static Matrix Placed(const Character& character, const Figure& figure);

  /// Where the held item goes, as the hand's bone is now.
  static Matrix InHand(const Character& character, int hand_bone,
                       const Matrix& grip);

  struct Weapon {
    Model model;
    /// What of it glows, a staff's gem, and how brightly, by the shader's
    /// emission, at its place in the model's shader.
    std::optional<Model> glow;
    float light = 0.0f;
    int emission = -1;
    Matrix grip;
    /// The same in the left hand, which is the mirror image of the right.
    Matrix off_grip;
    /// Along the blade, in the model's own units.
    Vector3 hilt;
    Vector3 tip;
    /// How far the bag's picture leans it, in degrees: a flask stands.
    float lean;
    /// How much of it the bag's picture shows, from its top, as a share.
    float shown = 1.0f;
  };

  /// Draws the weapon at the place, in the colour, with its gem glowing
  /// when it glows.
  static void DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                         bool glows);

  const Character& For(const Figure& figure) const;

  /// What the figure holds: its own weapon, or the one it's armed with.
  uint32_t WeaponOf(const Figure& figure) const;

  /// A second weapon the figure wears, in its off hand, or nullptr.
  const Weapon* SecondOf(const Figure& figure) const;

  /// A move, and when in it and in the swing the blow lands, and how long
  /// each lasts.
  struct Swing {
    skills::Move move;
    float move_hit_ms = 0.0f;
    float move_ms = 0.0f;
    float hit_ms = 0.0f;
    float swing_ms = 0.0f;
  };

  figures::Figures figures_;
  /// How many builds a player's id picks from, or 0 for all.
  uint32_t builds_by_id_ = 0;
  std::vector<Character> characters_;
  std::map<uint32_t, Weapon> weapons_;
  /// What a figure holds that holds nothing of its own.
  uint32_t armed_ = 0;
  std::optional<Swing> swing_;
  /// Each skill's move, by the skill's id.
  std::map<uint32_t, skills::Move> moves_;
  /// The emotes, by id, for their moves.
  std::map<uint32_t, skills::Emote> emotes_;
  skills::Move ride_;
  Shader shader_;
  /// The light the figure gives off, in the shader, to light it up.
  int emission_ = -1;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
