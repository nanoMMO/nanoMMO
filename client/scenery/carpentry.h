#ifndef NANOMMO_CLIENT_SCENERY_CARPENTRY_H_
#define NANOMMO_CLIENT_SCENERY_CARPENTRY_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/render/parting.h"
#include "client/render/triangles.h"
#include "client/scenery/flames.h"
#include "client/scenery/leafage.h"
#include "client/scenery/room_walls.h"
#include "client/scenery/shapes.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// A light that stands still, which the ground and the walls round it are
/// painted with as the land loads.
struct StillLight {
  Vector3 at{};
  float reach = 8.0f;
  /// 1 for a street lantern.
  float strength = 1.0f;
  /// In a room, whose walls keep it in.
  bool indoors = false;
  /// Reaches no figure, as a lamp on an upper floor.
  bool walls_alone = false;
};

/// A sign or a lamp, its hook, and the level way that it doesn't swing.
struct Hung {
  Vector3 at{};
  Vector3 along{};
  std::vector<Face> faces;
  /// What shows up close.
  std::vector<Face> fine;
};

/// A line that hangs between two places and sways across the way it goes.
struct HungLine {
  Vector3 from{};
  Vector3 to{};
  /// Meters that a light wind moves its middle.
  float slack = 0.22f;
  std::vector<Face> faces;
};

/// The part of a house that a face goes with when the client cuts the house
/// open around a player inside. The first four are the sides of the ground
/// floor by their quarter, and kShell is what's over it.
enum class HousePart : uint8_t {
  kFront,
  kRight,
  kBack,
  kLeft,
  kCeiling,
  kShell,
  kRoom
};
inline constexpr int kHouseParts = 7;

/// A door as it hangs when closed.
struct HungDoor {
  std::vector<Face> faces;
  /// The ends of its hinge line.
  Vector3 foot{};
  Vector3 head{};
  /// Unit vectors on the plan, from the hinge to the latch and into the house.
  Vector3 across{};
  Vector3 inward{};
  float wide = 0.0f;
};

/// What a building is made of.
struct BuiltParts {
  /// Closed solids, which show from afar and cast shadows.
  std::vector<Face> solid;
  /// What shows from afar without casting a shadow.
  std::vector<Face> trim;
  /// What shows up close.
  std::vector<Face> fine;
  /// Behind the openings of the walls, shown with `fine`.
  std::vector<Face> inside;
  /// Panes that are seen through, shown with `fine`, and the opaque ones that
  /// stand in for them and the inside from afar.
  std::vector<Face> glass;
  std::vector<Face> panes;
  std::vector<HungDoor> doors;
  /// The faces from these places on go with `part`. Empty for what isn't cut
  /// open.
  struct Cut {
    HousePart part = HousePart::kShell;
    std::size_t solid = 0;
    std::size_t trim = 0;
    std::size_t fine = 0;
    std::size_t inside = 0;
    std::size_t glass = 0;
  };
  std::vector<Cut> cuts;
  void Begin(HousePart part) {
    cuts.push_back({.part = part,
                    .solid = solid.size(),
                    .trim = trim.size(),
                    .fine = fine.size(),
                    .inside = inside.size(),
                    .glass = glass.size()});
  }
  /// The tops of the chimneys that smoke.
  std::vector<Vector3> smoke;
  std::vector<StillLight> lights;
  /// Of the fires in its rooms.
  std::vector<Flame> flames;
  std::vector<Hung> signs;
  std::vector<Hung> lamps;
  std::vector<HungLine> lines;
  /// Radius of the trunk, of a tree, and its leaves.
  float girth = 0.0f;
  Leafage leafage;
  /// The top of the rod on a spire, which leans away from the middle.
  std::optional<Vector3> tip;
  /// Lets the lamplight by, as a lamp's post and a lit tree's boughs do.
  bool open = false;
};

/// A part of a town, and the place that says which chunk it goes in.
struct Raised {
  Vector3 at{};
  BuiltParts parts;
  /// How it gives way before the player. What lies on the ground doesn't.
  std::optional<Parting::Of> gives;
  /// Index into Terrain::rooms(), or -1.
  int room = -1;
};

/// A wall's face. Its quarter counts from the front, 0, by way of the right, 1.
struct Side {
  int quarter = 0;
  /// In meters, half its length, and from the building's middle out to it.
  float half = 0.0f;
  float out = 0.0f;
};

/// Builds in a building's meters, x to the right of its front, y up from
/// its floor and z out of its front, and bends what it builds as the building
/// leans. What touches the ground stays where it is, for the footprint to fit.
class Carpenter {
 public:
  Carpenter(const Frame& frame, uint32_t seed, float crooked, float snow,
            BuiltParts& parts);

  /// Moves and turns what's built next, as a floor out of line with the ones
  /// under it.
  void Shift(float x, float z, float yaw);

  Vector3 At(float x, float y, float z) const;
  Vector3 On(const Side& side, float u, float y, float off) const;

  /// From 0 to 1, the same for a seed on each machine.
  float Dice(int i, int die) const { return Roll(seed_, i, die); }

  uint32_t seed() const { return seed_; }
  float snow() const { return snow_; }
  float crooked() const { return crooked_; }
  BuiltParts& parts() { return parts_; }

  using Paint = std::function<Color(int quarter, float u, float y)>;

  /// A closed box of walls in panels about a meter across.
  void Walls(float x0, float x1, float z0, float z1, float low, float high,
             const Paint& paint);

  /// A closed box on a wall, standing from `from` to `to` out of it.
  void Slab(std::vector<Face>& faces, const Side& side, float left, float low,
            float right, float high, float from, float to, Color color) const;

  /// As Slab, without the back that the wall hides.
  void Plate(std::vector<Face>& faces, const Side& side, float left, float low,
             float right, float high, float to, Color color) const;

  void Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
           Color color) const;
  void Box(std::vector<Face>& faces, Vector3 low, Vector3 high, Color sides,
           Color top) const;

  /// A beam laid on a wall from one place to another.
  void Timber(const Side& side, float u0, float y0, float u1, float y1,
              float wide, Color color);

  /// Timbers across a panel of a wall, in one of kPatterns ways.
  static constexpr int kPatterns = 6;
  void Pattern(const Side& side, const Hole& panel, int pattern, bool mirrored,
               Color color);

  /// Courses of stones over a wall but for its openings.
  void Stones(const Side& side, const Hole& wall,
              const std::vector<Hole>& leave, Color stone, float tall);

  /// Bigger stones up a wall's end.
  void Quoins(const Side& side, float low, float high, Color stone);

  struct Glazing {
    float u = 0.0f;
    float low = 0.0f;
    float wide = 0.8f;
    float tall = 1.0f;
    Color glass{};
    Color frame{};
    /// A clear color for none.
    Color shutters = BLANK;
    Color flowers = BLANK;
    bool arched = false;
    /// Nobody up, instead of a roll for the window.
    std::optional<bool> dark;
  };
  struct Glazed {
    WallOpening opening;
    bool dark = false;
  };
  /// The wall has to leave the opening out.
  Glazed Window(const Side& side, const Glazing& glazing);

  /// A side as a wall `thick` meters deep, for its shell and the room behind.
  RoomWall WallOf(const Side& side, float thick,
                  std::vector<WallOpening> openings) const;

  /// A stack of `rings`, each its radius and height, closed at both ends.
  void Turned(std::vector<Face>& faces, float x, float z,
              const std::vector<Vector2>& rings, int sides, Color color,
              Color top) const;

  /// Snow in a round-edged heap, where there is snow.
  void SnowOn(Vector3 low, Vector3 high);

  /// A lantern, and its light when it's lit. It hangs `drop` meters under a
  /// hook, or stands when that's 0.
  void Lantern(Vector3 at, float size, Color iron, Color glass, float reach,
               float strength, float drop = 0.0f);

  /// A lantern that hangs `drop` meters under a place indoors, of few faces.
  void Lamp(Vector3 under, float drop, float size, Color iron, Color glass,
            const StillLight& light);

  /// The dark or the light of a window's pane.
  Color Pane(Color glass, int i) const;

 private:
  Frame frame_;
  uint32_t seed_;
  float crooked_;
  float snow_;
  BuiltParts& parts_;
  float shift_x_ = 0.0f;
  float shift_z_ = 0.0f;
  float shift_yaw_ = 0.0f;
  float lean_x_ = 0.0f;
  float lean_z_ = 0.0f;
  float bend_x_ = 0.0f;
  float bend_z_ = 0.0f;
  float twist_ = 0.0f;
  float phase_ = 0.0f;
  int rolls_ = 0;
};

/// A roof over walls half `along` by half `across` a meter, whose ridge runs
/// along x, or along z where it's `turned`.
struct RoofShape {
  float along = 2.0f;
  float across = 2.0f;
  bool turned = false;
  bool hipped = false;
  /// Of the walls' tops.
  float top = 0.0f;
  float slope = 1.4f;
  float overhang = 0.4f;
  float sweep = 0.5f;
  float sag = 0.1f;

  float run() const { return along + overhang; }
  float span() const { return across + overhang; }
  /// How far under the ridge the roof is at a distance from it.
  float Drop(float away) const;
  /// Of the underside, r along the ridge and t across it.
  float Height(float r, float t) const;
  float ridge() const { return top + Drop(across) + 0.03f; }

  /// Its slopes, 2 with gables and 4 when hipped, each from 0 to 1 along its
  /// eaves and from 0 to 1 up to the ridge.
  int slopes() const { return hipped ? 4 : 2; }
  Vector2 Plan(int slope, float along_eaves, float up) const;
};

/// As thick as tiles and the boards under them.
inline constexpr float kRoofThick = 0.12f;

/// A roof with its courses of tiles, its ridge, its boards along the gables,
/// its snow and its icicles.
void AddRoof(Carpenter& carpenter, const RoofShape& roof, Color tiles,
             Color boards);

/// The wall under a roof's gables, closed under its tiles but for the openings,
/// which are the same in both and in their middle.
void AddGables(Carpenter& carpenter, const RoofShape& roof, Color walls,
               const std::vector<WallOpening>& openings);

/// A window under a little roof, on the side of the ridge that `side`,
/// 1 or -1, says.
void AddDormer(Carpenter& carpenter, const RoofShape& roof, float r, float side,
               float wide, Color walls, Color beams, Color tiles, Color glass,
               Color inside);

/// A stack that rises over the ridge, where the last floor is `floor`.
void AddChimney(Carpenter& carpenter, const RoofShape& roof, float r, float t,
                float over, Color stone, int index);

/// The bay of small panes on a wall, of a shop or hung from a floor.
struct Bay {
  float u = 0.0f;
  float wide = 2.0f;
  float out = 0.5f;
  float low = 0.3f;
  float sill = 0.9f;
  float head = 2.2f;
  float high = 2.4f;
  bool hung = false;
  Color paint{};
  Color glass{};
  Color tiles{};
  bool dark = false;
};
/// Returns the opening behind its glass.
WallOpening AddBay(Carpenter& carpenter, const Side& side, const Bay& bay);

/// A bracket that carries a floor, curved like a ship's knee.
void AddBracket(Carpenter& carpenter, const Side& side, float u, float top,
                float reach, float tall, Color wood);

/// The shape that a trade's sign has, on an iron arm out from a wall.
void AddSign(Carpenter& carpenter, const Side& side, float u, float y,
             world::Trade trade, Color iron);

inline constexpr Color kSnowWhite = {205, 214, 230, 255};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CARPENTRY_H_
