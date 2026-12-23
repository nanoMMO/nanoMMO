#ifndef NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
#define NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/renderer.h"
#include "client/scenery/arch.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/basalt.h"
#include "client/scenery/eruption.h"
#include "client/scenery/vista.h"
#include "common/content/content.h"
#include "common/content/items.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// What the login screens want of their scene.
struct LoginView {
  /// In the order the camera goes through them.
  enum class Place { kShore, kGates, kCamp, kNew };

  struct World {
    std::string name;
    /// From 0, empty, to 1.
    float busy = 0.0f;
    /// Whether this client can go there.
    bool open = true;
  };

  Place place = Place::kShore;
  std::vector<World> worlds;
  int world = 0;
  /// What the pointer is over, or -1.
  int pointed = -1;
  std::vector<Figure> characters;
  uint32_t picked = 0;
  std::optional<Figure> draft;
  /// In radians, as the player has turned who's picked.
  float turn = 0.0f;
  /// The camera goes on in, as the loading screen covers it.
  bool entering = false;
  /// Where the mouse is from the middle of the window, from -1 to 1, which the
  /// camera leans to.
  Vector2 pointer{0.0f, 0.0f};
  /// While the login server is asked something.
  bool asking = false;
  /// How many times it has said no, which dims the lava.
  int refused = 0;
  /// How much has been typed, which stirs the crater.
  int typed = 0;
  /// How many times the draft's looks have changed, for the brazier to flare.
  int restyled = 0;
  /// From 0 to 1, as GraphicsSettings::heavy_blows, for flashes and shakes.
  float jolts = 1.0f;
};

/// Where in the window the scene has something, in points.
struct LoginSpot {
  Vector2 top{0.0f, 0.0f};
  Vector2 foot{0.0f, 0.0f};
  /// Half its width.
  float half = 0.0f;
  /// From 0, out of view or on its way, to 1.
  float shown = 0.0f;
};

struct LoginSpots {
  /// As the view had them.
  std::vector<LoginSpot> worlds;
  std::vector<LoginSpot> characters;
  /// How bright the fire in front of the camera is, about 1.
  float glow = 1.0f;
};

/// A lava sea at dusk that the login screens' camera goes through, on the
/// world's renderer, which it leaves clean.
class LoginScene {
 public:
  LoginScene(Renderer& renderer, const Content& content);
  ~LoginScene();

  LoginScene(const LoginScene&) = delete;
  LoginScene& operator=(const LoginScene&) = delete;

  /// Moves the camera and what stands there. The size is in points.
  void Update(const LoginView& view, float seconds, float width, float height);

  /// On top of the renderer's own Draw, in the same frame.
  void Draw() const;

  const LoginSpots& spots() const { return spots_; }

  /// Lightning since the last call, in meters from the camera and from -1, the
  /// left, to 1, the right.
  struct Thunder {
    float away = 0.0f;
    float pan = 0.0f;
  };
  std::vector<Thunder> TakeThunder();

  /// How near the camera is to the volcano and to the campfire, from 0 to 1.
  float by_lava() const;
  float by_fire() const;

  /// Whether the camera has gone through a gate since the last call.
  bool TakePassed() { return std::exchange(passed_, false); }

  /// The renderer's own for the light shafts, which are gone by the camp,
  /// where a bright gem would throw one over who holds it.
  Atmosphere ShaftLight() const;

 private:
  struct Gate {
    Vector3 at{0.0f, 0.0f, 0.0f};
    const Vista* vista = nullptr;
    float risen = 0.0f;
    float rising = 0.0f;
    float lit = 0.0f;
    float wait = 0.0f;
    /// From 0 to 1, as its runes light one after the other.
    float woken = 0.0f;
    /// How far the land shows through the light.
    float open = 0.0f;
    /// As far as a ring of light has gone, or 1 for none.
    float ring = 1.0f;
  };

  struct Standing {
    Figure figure;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float formed = 0.0f;
    float wait = 0.0f;
    /// In seconds into sitting down, or 0 on their feet.
    float seated = 0.0f;
  };

  /// How a character is to stand.
  struct Stance {
    Vector3 to;
    float yaw = 0.0f;
    bool sits = false;
    /// In seconds, before they show.
    float wait = 0.0f;
  };

  struct Pose {
    Vector3 at;
    Vector3 look;
    float fovy;
  };

  void MoveGates(const LoginView& view, float seconds);
  void MoveCharacters(const LoginView& view, float seconds);
  void MoveFire(const LoginView& view, float seconds);
  void Stand(Figure figure, const Stance& stance, float seconds);
  std::vector<PointLight> FireLights() const;
  void Light(Atmosphere& atmosphere) const;
  Pose PoseAt(float along) const;
  void MoveCamera(const LoginView& view, float seconds, float aspect);
  void Locate(const LoginView& view, float width, float height);
  /// How near a camera there is to going through the gate, from 0 to 1.
  float RushAt(float z) const;
  void DrawPlume() const;
  void DrawMist() const;
  void DrawGates() const;
  void DrawRunes() const;
  void DrawEruption() const;
  void DrawEmbers() const;
  void DrawFire() const;
  void DrawRush() const;

  bool Rides(const Figure& figure) const;

  Renderer& renderer_;
  ItemTable items_;
  Terrain terrain_;
  Volcano volcano_;
  Arch arch_;
  Eruption eruption_;
  /// The emote the others by the fire hold, or 0.
  uint32_t sit_ = 0;
  Shader shader_;
  Shader gate_shader_;
  Shader plume_shader_;
  Model slopes_{};
  Model runs_{};
  Model columns_{};
  Model stones_{};
  Model core_{};
  Model brazier_{};
  std::map<std::string, Gate> gates_;
  std::map<uint32_t, Standing> standing_;
  float clock_ = 0.0f;
  bool placed_ = false;
  /// Where the camera is on its way, from 0 on the shore to 3, and what it
  /// follows there.
  float along_ = 0.0f;
  float leading_ = 0.0f;
  float gate_x_ = 0.0f;
  float gate_leading_ = 0.0f;
  float gate_z_ = 0.0f;
  float row_x_ = 0.0f;
  float row_leading_ = 0.0f;
  float picked_x_ = 0.0f;
  float picked_leading_ = 0.0f;
  /// In meters back from the line, for a wide one to fit.
  float back_ = 0.0f;
  float back_leading_ = 0.0f;
  float pushed_ = 0.0f;
  float rush_ = 0.0f;
  Vector2 lean_{0.0f, 0.0f};
  Vector2 leaning_{0.0f, 0.0f};
  /// The answers of the view before, to tell a new one by.
  int refused_ = 0;
  int typed_ = 0;
  int restyled_ = 0;
  uint32_t was_picked_ = 0;
  bool was_entering_ = false;
  LoginView::Place was_ = LoginView::Place::kShore;
  float jolts_ = 1.0f;
  /// From 0 to 1, after each key.
  float stirred_ = 0.0f;
  /// The share of its usual glow that the lava gives off.
  float glow_ = 1.0f;
  float dimmed_ = 0.0f;
  /// From 1 as someone's picked, down to 0.
  float flare_ = 0.0f;
  float flared_at_ = -10.0f;
  Vector3 flares_{0.0f, 0.0f, 0.0f};
  bool passed_ = false;
  float aspect_ = 16.0f / 9.0f;
  Camera3D camera_{};
  LoginSpots spots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
