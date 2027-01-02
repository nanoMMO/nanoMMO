#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_MASONRY_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_MASONRY_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// What masonry.glsl makes a face look like, by the alpha of the color.
enum class Stuff {
  kAshlar,
  kFlags,
  kSlate,
  kWood,
  /// A window from outside, lit at night, and from inside, bright by day.
  kGlass,
  kPane,
  kPlaster,
  kTrim,
  kLeaf,
  kRock,
  kMetal,
  kCloth,
  kFlame,
  kWater,
  kLawn,
  kBooks,
  kDark,
  /// One stone of a mesh that has joints as geometry, in one color.
  kStone,
  /// A window of colored glass from outside and from inside, whose tint has the
  /// size and design for stained.glsl.
  kStained,
  kStainedPane,
};

struct Skin {
  Stuff stuff = Stuff::kAshlar;
  Color tint = WHITE;
  /// In meters, for two walls not to have the same blocks.
  Vector2 shift{};
  /// The tint's share at a face's foot and head, for the corners' shade.
  float foot = 1.0f;
  float head = 1.0f;
};

/// Triangles with a place on the wall in meters, for the courses to follow.
class Masonry {
 public:
  struct Corner {
    Vector3 at;
    Vector3 normal;
    Vector2 uv;
    Color tint;
  };

  /// Turned to face the way the normals point.
  void Add(const Corner& a, const Corner& b, const Corner& c, Stuff stuff);
  void Add(const Corner& a, const Corner& b, const Corner& c, const Corner& d,
           Stuff stuff);
  /// Flat, with the uv from the way it faces.
  void AddFlat(Vector3 a, Vector3 b, Vector3 c, Vector3 out, const Skin& skin);
  void AddFlat(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 out,
               const Skin& skin);

  int triangles() const { return static_cast<int>(colors_.size() / 12); }
  int corners() const { return static_cast<int>(colors_.size() / 4); }

  Vector3 At(int corner) const;
  Vector3 NormalAt(int corner) const;
  Corner CornerAt(int corner) const;
  Stuff StuffAt(int corner) const;
  /// The share of the sky's light, where 1 is the open air, and torchlight.
  Vector2 LightOf(int corner) const;
  void Move(Vector3 by);
  /// Puts the triangles of another one behind these, with their light.
  void Append(const Masonry& other);
  /// Gives back the memory kept for more triangles.
  void Fit();
  /// As LightOf() gives it back.
  void Light(int corner, float sky, float torches);
  /// More torchlight than it has, but for panes and flames.
  void Warm(int corner, float torches);
  /// How bright the panes from that corner on are at night, or a lantern's.
  void Shine(int from, float glow);

  Mesh Upload() const;

 private:
  void Push(const Corner& corner, unsigned char stuff);

  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<float> uvs_;
  std::vector<float> light_;
  std::vector<unsigned char> colors_;
};

/// A wall's face, flat or round, by meters along it, the height over the sea,
/// and how far out of it.
class WallFrame {
 public:
  static WallFrame Flat(Vector3 origin, Vector3 along, Vector3 out);
  /// By meters along the circle from east through south.
  static WallFrame Round(Vector3 middle, float radius, bool inward = false);

  Vector3 At(float u, float v, float out) const;
  Vector3 Out(float u) const;
  Vector3 Along(float u) const;
  bool round() const { return radius_ > 0.0f; }
  float radius() const { return radius_; }

 private:
  Vector3 origin_{};
  Vector3 along_{1.0f, 0.0f, 0.0f};
  Vector3 out_{0.0f, 0.0f, 1.0f};
  float radius_ = 0.0f;
  float way_ = 1.0f;
};

/// An opening's outline on a face.
struct Gap {
  float middle = 0.0f;
  float half = 0.0f;
  float sill = 0.0f;
  /// Where the arch starts, or the top for a flat one.
  float spring = 0.0f;
  float top = 0.0f;
  bool round = false;

  float Low(float u) const;
  float High(float u) const;
  /// Half of the width at the height `v`, and 0 over and under it.
  float Reach(float v) const;
  /// Along it, for the curve to look like one.
  std::vector<float> Stops() const;
  /// From the left foot over the top to the right foot, or all round.
  std::vector<Vector2> Outline() const;
  /// Drawn in by so much on all sides.
  Gap Inside(float by) const;
};

struct FaceShape {
  float u0 = 0.0f;
  float u1 = 0.0f;
  float v0 = 0.0f;
  float v1 = 0.0f;
  std::vector<Gap> gaps;
  /// The top's line from u0 to u1 in place of v1, for a gable.
  std::vector<Vector2> crest;
  /// In meters, how far apart the corners are at most.
  float step_u = 3.0f;
  float step_v = 100.0f;
};

void AddFace(Masonry& masonry, const WallFrame& frame, const FaceShape& shape,
             const Skin& skin);

/// The stretches from u0 to u1 that no gap cuts at the height, as from and to.
std::vector<Vector2> Runs(float u0, float u1, float v,
                          std::span<const Gap> gaps);

/// A gap filled in, so far out of the face.
void AddPane(Masonry& masonry, const WallFrame& frame, const Gap& gap,
             float out, const Skin& skin);

/// From a gap's edge back to the same gap drawn in, so far behind the face.
void AddReveal(Masonry& masonry, const WallFrame& frame, const Gap& outer,
               const Gap& inner, float from, float to, const Skin& skin);

/// A profile swept along a line on the face, by how far to the line's left and
/// out of the face.
void AddMould(Masonry& masonry, const WallFrame& frame,
              std::span<const Vector2> line, bool closed,
              std::span<const Vector2> profile, const Skin& skin);

/// In radians about the up axis, as raylib turns.
void AddBox(Masonry& masonry, Vector3 middle, Vector3 half, float yaw,
            const Skin& skin);

/// A box between two points, as thick as twice each half.
void AddBeam(Masonry& masonry, Vector3 from, Vector3 to, float half_across,
             float half_up, const Skin& skin);

/// Turned about the axis, by radius and height, over part of a turn.
void AddLathe(Masonry& masonry, Vector3 axis, std::span<const Vector2> profile,
              int sides, bool smooth, const Skin& skin, float from = 0.0f,
              float sweep = 1.0f);

/// What the stones of one mesh have in common, whose tones are off `stone` by
/// a dice each.
struct Dressed {
  Color stone = WHITE;
  Color warm = WHITE;
  Color cool = WHITE;
  Color mortar = GRAY;
  /// In meters, of a stone's face.
  float wide = 1.2f;
  float tall = 0.6f;

  Color Tone(uint32_t seed, int i) const;
};

/// A round shaft in courses of beveled stones on a core of mortar, with the
/// profile from the foot up, by radius and height.
void AddShaft(Masonry& masonry, Vector3 axis, std::span<const Vector2> profile,
              const Dressed& stones, uint32_t seed);

/// A face in courses of beveled stones on a bed of mortar, as the wall of the
/// town has them, which leave the gaps open. `shade` has the shade at the foot
/// and head.
void AddStones(Masonry& masonry, const WallFrame& frame, const FaceShape& shape,
               const Dressed& stones, const Skin& shade, uint32_t seed);

struct Ring {
  Vector3 middle;
  float half_across;
  float half_up;
};

/// A body through rings that each stand across the way, flat-shaded.
void AddLoft(Masonry& masonry, std::span<const Ring> rings, int sides,
             const Skin& skin);

/// From 0 to 1, the same on each machine.
float Dice(uint32_t seed, int i, int die);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_MASONRY_H_
