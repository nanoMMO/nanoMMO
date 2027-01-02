#ifndef NANOMMO_CLIENT_UI_NERD_WINDOW_H_
#define NANOMMO_CLIENT_UI_NERD_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/net/link.h"
#include "client/render/graphics.h"
#include "client/render/renderer.h"
#include "client/render/wires.h"
#include "common/content/combat.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct NerdFrame {
  /// Seconds since the previous frame.
  float took = 0.0f;
  /// CPU time in seconds for game logic, world and interface.
  float logic = 0.0f;
  float world = 0.0f;
  float interface = 0.0f;
  Renderer::Work work;
  /// Zero if the platform can't count them.
  Tally drawn;
  int figures = 0;
  int width = 0;
  int height = 0;
  bool online = false;
  /// Contents of the latest snapshot, and the server time in microseconds.
  int players = 0;
  int monsters = 0;
  int held = 0;
  int64_t sent = 0;
  /// Milliseconds.
  float round_trip = 0.0f;
  /// Interpolation delay in milliseconds.
  float behind = 0.0f;
  /// Interpolation::Wait(), in seconds.
  std::optional<double> wait;
  int waiting = 0;
  Traffic traffic;
};

/// Displayed values, averaged over kEvery seconds.
struct NerdNumbers {
  float frames = 0.0f;
  /// Milliseconds.
  float frame = 0.0f;
  float worst = 0.0f;
  float logic = 0.0f;
  float world = 0.0f;
  float interface = 0.0f;
  /// Snapshots per second, bytes per second in and out, and bytes per snapshot.
  float updates = 0.0f;
  float received = 0.0f;
  float sent = 0.0f;
  float update = 0.0f;
};

/// The network's part as lines of a name and a value, for other programs.
std::string Listed(const NerdNumbers& numbers, const NerdFrame& frame);

class NerdWindow {
 public:
  static constexpr double kEvery = 0.5;
  static constexpr int kGraph = 160;

  /// Opening copies the player's settings, and closing restores them.
  void Toggle(const Drawing& drawing);
  void Close() { open_ = false; }
  bool open() const { return open_; }

  /// Returns whether numbers() are new, once per kEvery.
  bool Add(const NerdFrame& frame, double now);
  const NerdNumbers& numbers() const { return numbers_; }

  /// Shows the formulas of a player's blow, an EVENT_HIT with a roll.
  void Struck(const protocol::Event& blow) { blow_ = blow; }

  void Build(const combat::Combat& rules);

  WireLook look() const { return open_ ? look_ : WireLook::kPicture; }
  Renderer::Parts parts() const { return open_ ? parts_ : Renderer::Parts(); }
  Drawing Applied(const Drawing& drawing) const;
  bool server_places() const { return open_ && server_places_; }

 private:
  bool open_ = false;
  WireLook look_ = WireLook::kOver;
  Renderer::Parts parts_;
  Drawing drawing_;
  bool server_places_ = false;

  NerdFrame last_;
  NerdNumbers numbers_;
  std::optional<protocol::Event> blow_;
  std::optional<double> since_;
  int frames_ = 0;
  float took_ = 0.0f;
  float worst_ = 0.0f;
  float logic_ = 0.0f;
  float world_ = 0.0f;
  float interface_ = 0.0f;
  int updates_ = 0;
  int64_t update_seen_ = 0;
  Traffic before_;
  /// Ring buffer of frame times in milliseconds. next_ is the oldest.
  std::array<float, kGraph> graph_{};
  int next_ = 0;
};

/// Rings at the server positions, with lines to where units are drawn.
void DrawServerPlaces(const protocol::World& newest,
                      const std::vector<Figure>& figures,
                      const Terrain& terrain, const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_NERD_WINDOW_H_
