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

/// Input of the 3D scene from the login UI.
struct LoginView {
  /// Stations along the camera path, in order.
  enum class Place { kShore, kGates, kCamp, kNew };

  struct World {
    std::string name;
    /// Population, [0, 1].
    float busy = 0.0f;
    /// Whether this client can join.
    bool open = true;
  };

  Place place = Place::kShore;
  std::vector<World> worlds;
  int world = 0;
  /// Hovered index, or -1.
  int pointed = -1;
  std::vector<Figure> characters;
  uint32_t picked = 0;
  std::optional<Figure> draft;
  /// Rotation of the selected character in radians.
  float turn = 0.0f;
  /// Moves the camera forward during the fade to the loading screen.
  bool entering = false;
  /// Mouse position for parallax, [-1, 1] from the window's center.
  Vector2 pointer{0.0f, 0.0f};
  /// A request to the login server is pending.
  bool asking = false;
  /// Counter of failed requests. A change dims the lava.
  int refused = 0;
  /// Counter of typed characters. A change makes the crater brighter.
  int typed = 0;
  /// Counter of appearance changes. A change flares up the brazier.
  int restyled = 0;
  /// GraphicsSettings::heavy_blows. Scales flashes and shaking, [0, 1].
  float jolts = 1.0f;
};

/// Projected position of a world or a character for the UI. Points.
struct LoginSpot {
  Vector2 top{0.0f, 0.0f};
  Vector2 foot{0.0f, 0.0f};
  /// Half width.
  float half = 0.0f;
  /// Visibility, [0, 1]. 0 outside the view or during a camera move.
  float shown = 0.0f;
};

struct LoginSpots {
  /// Same order as in LoginView.
  std::vector<LoginSpot> worlds;
  std::vector<LoginSpot> characters;
  /// Brightness of the nearest fire, about 1.
  float glow = 1.0f;
};

/// Volcanic background scene of the login screens. Uses the world's Renderer
/// and resets it in the destructor.
class LoginScene {
 public:
  LoginScene(Renderer& renderer, const Content& content);
  ~LoginScene();

  LoginScene(const LoginScene&) = delete;
  LoginScene& operator=(const LoginScene&) = delete;

  /// width and height are in points.
  void Update(const LoginView& view, float seconds, float width, float height);

  /// Call after Renderer::Draw() in the same frame.
  void Draw() const;

  const LoginSpots& spots() const { return spots_; }

  /// Lightning since the last call. Meters, and stereo pan in [-1, 1].
  struct Thunder {
    float away = 0.0f;
    float pan = 0.0f;
  };
  std::vector<Thunder> TakeThunder();

  /// Volumes of the lava and the campfire sounds, [0, 1].
  float by_lava() const;
  float by_fire() const;

  /// Whether the camera passed a gate since the last call.
  bool TakePassed() { return std::exchange(passed_, false); }

  /// The renderer's atmosphere for PostProcess::set_sun(). Fades out the shafts
  /// at the camp, where bright gems would cast them.
  Atmosphere ShaftLight() const;

 private:
  struct Gate {
    Vector3 at{0.0f, 0.0f, 0.0f};
    const Vista* vista = nullptr;
    float risen = 0.0f;
    float rising = 0.0f;
    float lit = 0.0f;
    float wait = 0.0f;
    /// Progress of the runes lighting up, [0, 1].
    float woken = 0.0f;
    /// Opacity of the land behind the gate.
    float open = 0.0f;
    /// Progress of the light ring, 1 when done.
    float ring = 1.0f;
  };

  struct Standing {
    Figure figure;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float formed = 0.0f;
    float wait = 0.0f;
    /// Seconds into the sitting animation, 0 while standing.
    float seated = 0.0f;
  };

  /// Target position and pose of a character.
  struct Stance {
    Vector3 to;
    float yaw = 0.0f;
    bool sits = false;
    /// Delay in seconds before it appears.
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
  /// Proximity of the camera to the gate it passes, [0, 1].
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
  /// Id of the emote for sitting, or 0.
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
  /// Camera position along the path, from 0 at the shore to 3. The *_leading_
  /// members are the first stage of the smoothing in Follow().
  float along_ = 0.0f;
  float leading_ = 0.0f;
  float gate_x_ = 0.0f;
  float gate_leading_ = 0.0f;
  float gate_z_ = 0.0f;
  float row_x_ = 0.0f;
  float row_leading_ = 0.0f;
  float picked_x_ = 0.0f;
  float picked_leading_ = 0.0f;
  /// Distance of the camera from the characters in meters.
  float back_ = 0.0f;
  float back_leading_ = 0.0f;
  float pushed_ = 0.0f;
  float rush_ = 0.0f;
  Vector2 lean_{0.0f, 0.0f};
  Vector2 leaning_{0.0f, 0.0f};
  /// Previous LoginView values, for detecting changes.
  int refused_ = 0;
  int typed_ = 0;
  int restyled_ = 0;
  uint32_t was_picked_ = 0;
  bool was_entering_ = false;
  LoginView::Place was_ = LoginView::Place::kShore;
  float jolts_ = 1.0f;
  /// Set by typing, decays to 0.
  float stirred_ = 0.0f;
  /// Emission of the lava relative to normal.
  float glow_ = 1.0f;
  float dimmed_ = 0.0f;
  /// Set to 1 by a selection, decays to 0.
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
