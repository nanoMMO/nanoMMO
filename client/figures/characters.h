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
#include "client/figures/moves.h"
#include "client/physics/physics.h"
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

  void Hold(uint32_t id, const items::Look& look, Shader shader);

  /// For figures without a weapon of their own, such as a monster.
  void Arm(uint32_t id, const items::Look& look, Shader shader);

  /// In m/s, for the strides to keep up with.
  void MoveAt(float walk, float run);

  /// Lands the move's blow at the moment the fight has.
  void SwingWith(const skills::Skill& skill, const monsters::Fight& fight,
                 const items::Weapon& weapon);

  void Wear(uint32_t id, const items::Look& look,
            items::Slot slot = items::SLOT_NONE);

  /// Has the body's pieces ready to come off. The shader is one for what has
  /// no bones.
  void Loosen(const monsters::Body& body, Shader solid);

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

  /// One of the copies a fast move leaves. Draw it after what's solid.
  void DrawGhost(const Figure& figure, Color color) const;

  void DrawItem(uint32_t item) const;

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
  };

  /// What a figure wears, all in one mesh with its colors in it, which takes
  /// one draw call for the lot.
  struct Outfit {
    Mesh mesh;
    int drawn = 0;
  };

  /// A part that comes off at a bone, with the bones that go with it.
  struct Piece {
    Model model;
    std::vector<int> bones;
  };

  struct Character {
    Model model;
    bool dressed = false;
    std::optional<rig::Build> build;
    bool tinted = false;
    std::map<int, Garment> hairs;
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
    int hand = -1;
    int off_hand = -1;
    Joints joints{};
    /// By the bone each comes off at.
    std::map<int, Piece> pieces;
  };

  struct Pose {
    const ModelAnimation* clip;
    float frame;
  };

  static void Ready(Character& character, const rig::Rig& rig, Shader shader);

  static void Dress(Character& character, const figures::Figures& figures,
                    const std::vector<figures::Part>& body,
                    const std::vector<figures::Part>& hair_body);

  static void Unload(Character& character);

  const Mesh& Joined(
      const std::vector<std::pair<const Mesh*, Color>>& parts) const;

  /// How much slower than its clip a gait plays.
  static float Pace(const Character& character, protocol::Motion motion);
  static Pose PoseFor(const Character& character, protocol::Motion motion,
                      float time);

  void PoseAs(const Character& character, const Figure& figure) const;

  static Matrix Placed(const Character& character, const Figure& figure);

  static Matrix InHand(const Character& character, int hand_bone,
                       const Matrix& grip);

  struct Weapon {
    Model model;
    /// A staff's gem, with its brightness for the shader's emission.
    std::optional<Model> glow;
    float light = 0.0f;
    int emission = -1;
    Matrix grip;
    Matrix off_grip;
    /// In the model's own units.
    Vector3 hilt;
    Vector3 tip;
    float lean;
    float shown = 1.0f;
  };

  static void DrawWeapon(const Weapon& weapon, const Matrix& at, Color color,
                         bool glows);

  /// What has come off the figure, each where it lies.
  void DrawLoose(const Character& character, const Figure& figure,
                 Color color) const;

  const Character& For(const Figure& figure) const;

  uint32_t WeaponOf(const Figure& figure) const;

  const Weapon* SecondOf(const Figure& figure) const;

  struct Swing {
    skills::Move move;
    float move_hit_ms = 0.0f;
    float move_ms = 0.0f;
    float hit_ms = 0.0f;
    float swing_ms = 0.0f;
  };

  figures::Figures figures_;
  uint32_t builds_by_id_ = 0;
  std::vector<Character> characters_;
  mutable std::map<std::vector<std::pair<unsigned int, unsigned int>>, Outfit>
      outfits_;
  mutable int drawn_ = 0;
  std::map<uint32_t, Weapon> weapons_;
  uint32_t armed_ = 0;
  std::optional<Swing> swing_;
  std::map<uint32_t, skills::Move> moves_;
  std::map<uint32_t, skills::Emote> emotes_;
  skills::Move ride_;
  Shader shader_;
  int emission_ = -1;
  Shader solid_{};
  int solid_dissolve_ = -1;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CHARACTERS_H_
