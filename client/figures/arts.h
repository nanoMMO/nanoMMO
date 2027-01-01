#ifndef NANOMMO_CLIENT_FIGURES_ARTS_H_
#define NANOMMO_CLIENT_FIGURES_ARTS_H_

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/billows.h"
#include "client/figures/flits.h"
#include "client/figures/pieces.h"
#include "client/figures/strokes.h"
#include "client/scenery/atmosphere.h"
#include "common/content/skills.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a blade was, in seconds into the cast.
struct BladeAt {
  float at = 0.0f;
  Vector3 hilt;
  Vector3 tip;
  /// Of who holds it, which the arms turn about.
  Vector3 shoulders;
};

/// What the skills are drawn on, through one frame.
struct Canvas {
  Strokes& strokes;
  Pieces& pieces;
  Billows& billows;
  const Terrain& terrain;
  /// The camera's, all of one meter but the eye.
  Vector3 eye;
  Vector3 right;
  Vector3 up;
  Vector3 forward;
  /// In m/s, east and south.
  Vector2 wind{0.0f, 0.0f};
  /// From 0 at night to about 1 at noon.
  float daylight = 1.0f;
  /// The land's colors, for ground that breaks.
  std::optional<Look> look;
};

/// One art of a cast at one moment.
struct Moment {
  const skills::Fx& fx;
  /// The place, on the ground and `up` meters above it, and the caster's feet.
  Vector3 at;
  Vector3 feet;
  /// At one that the skill hits, as Fx.EACH has it.
  bool marked = false;
  float yaw = 0.0f;
  /// In seconds, into the cast and into the art.
  float now = 0.0f;
  float age = 0.0f;
  float span = 0.0f;
  float stay = 0.0f;
  uint32_t seed = 0;
  uint32_t index = 0;
  /// That of the caster, for an art without a color.
  Color own = WHITE;
  /// In degrees, how wide the skill reaches, or 0 for all round.
  float arc = 0.0f;
  /// In seconds into the cast, when its blows land.
  std::span<const float> blows;
  std::span<const BladeAt> blade;
  /// Of a skill with spots, those to come included.
  std::span<const Perch> perches;
  /// The share of the pieces to draw, less from afar and in a crowd.
  float many = 1.0f;
  /// How bright it's let be, which a crowd takes down.
  float calm = 1.0f;

  /// From 0 to 1 over for_ms, and over stay_ms after it.
  float Done() const;
  float Gone() const;
  float Random(uint32_t i, uint32_t what) const;
  Color Main() const;
  /// One of the shades by its number, or the main color without any.
  Color Shade(uint32_t i) const;
  uint32_t Seed() const { return seed * 31u + index; }
  int Count() const;
};

/// Draws one onto the canvas. SHOCK, SHAKE and LIGHT have more to them, which
/// Fx sees to.
void DrawArt(const Moment& moment, Canvas& canvas);

/// The color of a piece by its number, from the ground at the art's place for
/// one that TakesLand().
Color ShadeOn(const Moment& moment, const Canvas& canvas, uint32_t i);

/// In [0, 1), and the same for the same four.
float Random(uint32_t seed, uint32_t fx, uint32_t i, uint32_t what);

float EaseOut(float t);
float EaseIn(float t);
/// Slowly away, and slowly in.
float Smooth(float t);
/// Past 1 and back to it.
float Overshoot(float t);

Color Hot(Color color, float heat);
Vector3 AheadOf(float yaw);
Vector3 RightOf(float yaw);
Vector3 OnGround(const Terrain& terrain, Vector3 middle, Vector2 off,
                 float above);

/// How a line of the brush is laid on.
struct Paint {
  Strokes::Style style = Strokes::Style::kBrush;
  /// In meters, at its widest.
  float wide = 0.2f;
  Color color = WHITE;
  float bright = 2.0f;
  float cover = 1.0f;
  float seed = 0.0f;
  /// Where along it's the widest.
  float swell = 0.6f;
  /// How soon it is: less fills it out to its ends.
  float full = 0.7f;
  /// The stretch of it that's there, as shares of its length.
  float from = 0.0f;
  float to = 1.0f;
  /// From 1 to 0 as it dries, the start of it first by `ahead`.
  float left = 1.0f;
  float ahead = 0.0f;
  /// In meters, which a flame's or a wind's threads have gone along it.
  float flow = 0.0f;
  /// Lies on the ground, where it'd turn to the eye.
  bool flat = false;
};

/// A line through the points.
void PaintLine(Canvas& canvas, std::span<const Vector3> points,
               const Paint& paint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_ARTS_H_
