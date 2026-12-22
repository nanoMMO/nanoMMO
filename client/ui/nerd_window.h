#ifndef NANOMMO_CLIENT_UI_NERD_WINDOW_H_
#define NANOMMO_CLIENT_UI_NERD_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/net/link.h"
#include "client/render/graphics.h"
#include "client/render/renderer.h"
#include "client/render/wires.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A frame, as the window for nerds takes it in.
struct NerdFrame {
  /// In seconds, from the frame before to this one.
  float took = 0.0f;
  /// In seconds on the CPU, for the game's own work, for drawing the world and
  /// for drawing the interface.
  float logic = 0.0f;
  float world = 0.0f;
  float interface = 0.0f;
  Renderer::Work work;
  /// The whole frame but for the interface, or zero where it isn't counted.
  Tally drawn;
  int figures = 0;
  /// In pixels.
  int width = 0;
  int height = 0;
  /// False for a world that runs in the client.
  bool online = false;
  /// In the server's newest world, and when it was sent, in microseconds.
  int players = 0;
  int monsters = 0;
  int held = 0;
  int64_t sent = 0;
  /// In milliseconds.
  float round_trip = 0.0f;
  /// How far in the past everyone else is drawn, in milliseconds.
  float behind = 0.0f;
  /// Inputs sent that no world has answered.
  int waiting = 0;
  Traffic traffic;
};

/// What the window shows, averaged over kEvery seconds for it to be readable.
struct NerdNumbers {
  float frames = 0.0f;
  /// In milliseconds.
  float frame = 0.0f;
  float worst = 0.0f;
  float logic = 0.0f;
  float world = 0.0f;
  float interface = 0.0f;
  /// Worlds a second, bytes a second, and bytes in one world.
  float updates = 0.0f;
  float received = 0.0f;
  float sent = 0.0f;
  float update = 0.0f;
};

/// Stats for nerds, and the switches that show how the picture is made.
class NerdWindow {
 public:
  static constexpr double kEvery = 0.5;
  /// Frames in the graph.
  static constexpr int kGraph = 160;

  /// Opening turns the world to its picture with wires, from the settings the
  /// player has. Closing puts it all back.
  void Toggle(const GraphicsSettings& graphics);
  void Close() { open_ = false; }
  bool open() const { return open_; }

  /// now is in seconds.
  void Add(const NerdFrame& frame, double now);
  const NerdNumbers& numbers() const { return numbers_; }

  void Build();

  WireLook look() const { return open_ ? look_ : WireLook::kPicture; }
  Renderer::Parts parts() const { return open_ ? parts_ : Renderer::Parts(); }
  /// The player's settings, with what the window has switched off.
  GraphicsSettings Applied(const GraphicsSettings& graphics) const;
  bool server_places() const { return open_ && server_places_; }

 private:
  bool open_ = false;
  WireLook look_ = WireLook::kOver;
  Renderer::Parts parts_;
  GraphicsSettings graphics_;
  bool server_places_ = false;

  NerdFrame last_;
  NerdNumbers numbers_;
  /// When the numbers were last worked out, or std::nullopt before a frame.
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
  /// In milliseconds, the oldest at next_.
  std::array<float, kGraph> graph_{};
  int next_ = 0;
};

/// A ring where the server's newest world has each player and monster, joined
/// to where the client draws it.
void DrawServerPlaces(const protocol::World& newest,
                      const std::vector<Figure>& figures,
                      const Terrain& terrain, const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_NERD_WINDOW_H_
