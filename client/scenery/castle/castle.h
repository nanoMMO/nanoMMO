#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_

#include <functional>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/model.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.pb.h"

namespace nanommo {

/// A part of a castle in one draw or two, a tower or a floor of a wing.
struct CastlePart {
  Mesh main{};
  /// Drawn from nearby, on top of main.
  Mesh fine{};
  /// Drawn in place of fine from too far off to see in, over the doorways.
  Mesh shut{};
  BoundingBox box{};
  /// Drawn from this near alone, or 0 for a part seen from afar.
  float near = 0.0f;
  bool inside = false;
  bool flat = false;
};

/// A castle's meshes and lights, made from the plan that walkers go by.
class Castle {
 public:
  /// `castle` is as the content has it, around the middle of the land.
  Castle(ProgramPool& programs, const castle::Castle& castle, Place middle,
         const Look& look);
  /// `courts` is the height of the ground around it.
  Castle(ProgramPool& programs, CastleModel model, const castle::Look& look,
         float courts);
  ~Castle();

  Castle(const Castle&) = delete;
  Castle& operator=(const Castle&) = delete;

  /// That of the world with masonry.glsl, for the light and the fog.
  const Program& program() const { return program_; }
  /// The color of the flagstones.
  Color floor() const { return floor_; }
  /// For pieces that move in it.
  const Material& material() const { return material_; }

  /// The parts that `shown` takes, with their details within `fine` meters.
  /// Shadows leave the flat ones out.
  void Draw(
      Vector3 eye, float fine, bool shadows,
      const std::function<bool(const BoundingBox&)>& shown,
      const std::function<void(const Mesh&, const Material&)>& draw) const;

  /// What burns inside, whose light the walls have in their meshes, and what
  /// burns in the open.
  const std::vector<Lamp>& lamps() const { return lamps_; }
  const std::vector<Lamp>& lanterns() const { return lanterns_; }
  const std::vector<Spout>& spouts() const { return spouts_; }
  /// In the fireplaces, whose light the lamps have.
  const std::vector<Flame>& fires() const { return fires_; }

  /// How brightly the torches light the place from all round, from 0 to 1.
  float Torchlit(Vector3 at) const;

  /// From how low to how high the storey round the place goes, or the hall.
  /// The open air has none.
  std::optional<Vector2> StoreyAt(Vector3 at) const;

  /// Which way and how far along the floor the torches of a room throw the
  /// shade of someone in it, in meters. The open air has none.
  std::optional<Vector2> ThrownShade(Vector3 at) const;

  /// Adds the lights near the place to those of the land, all seen from above.
  /// Someone indoors has those on their storey, and who's outside has the
  /// lanterns once it's dark.
  void Lights(Vector3 at, float indoors, Vector2 storey, float lamplight,
              float clock, std::vector<PointLight>& lights) const;

  const std::vector<CastlePart>& parts() const { return parts_; }

 private:
  void Keep(const CastleModel::Part& made);

  Program program_;
  Texture2D noise_{};
  Material material_{};
  Color floor_{};
  std::vector<CastlePart> parts_;
  std::vector<Lamp> lamps_;
  std::vector<Lamp> lanterns_;
  std::vector<Spout> spouts_;
  std::vector<Flame> fires_;
  std::vector<BoundingBox> rooms_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_
