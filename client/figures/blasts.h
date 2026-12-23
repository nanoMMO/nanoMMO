#ifndef NANOMMO_CLIENT_FIGURES_BLASTS_H_
#define NANOMMO_CLIENT_FIGURES_BLASTS_H_

#include "client/figures/arts.h"

namespace nanommo {

/// The explosions, and what they throw and leave.
void DrawInrush(const Moment& m, Canvas& canvas);
void DrawFireball(const Moment& m, Canvas& canvas);
void DrawHurl(const Moment& m, Canvas& canvas);
void DrawScorch(const Moment& m, Canvas& canvas);
void DrawShell(const Moment& m, Canvas& canvas);
void DrawGeode(const Moment& m, Canvas& canvas);

/// First frame of an explosion, a star in two flat tones that faces the camera.
struct Star {
  float reach = 1.0f;
  int spikes = 17;
  /// Radius of the valleys between the spikes, as a share of `reach`.
  float valley = 0.42f;
  Color rim = BLACK;
  Color middle = WHITE;
};
void AddStar(const Moment& m, Canvas& canvas, Vector3 at, const Star& star);

/// Moves a ball out of the line from the camera to the caster, whom it would
/// hide.
Vector3 ClearOf(const Canvas& canvas, Vector3 chest, Vector3 at, float radius);

/// Age of an explosion that stands still at its peak, in seconds.
float Frozen(float age);

/// Rounds a time down to the last held pose. `poses` is per second, 0 for none.
float Posed(float seconds, float poses);

/// How many of `count` pieces to draw for an eye that is `away` meters off.
int Seen(int count, float away);

/// Path of a thrown piece that bounces and comes to rest.
struct Flight {
  Vector3 at;
  /// Seconds in the air, by which the piece tumbles.
  float aloft = 0.0f;
  bool rests = false;
};
Flight FlightOf(const Terrain& terrain, Vector3 from, Vector3 velocity,
                float seconds);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BLASTS_H_
