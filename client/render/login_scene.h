#ifndef NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
#define NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/renderer.h"
#include "client/scenery/arch.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/basalt.h"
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
};

/// The color of a world's gate, which goes by its name.
Color GateLight(const std::string& world);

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

  /// The renderer's own for the light shafts, which are gone by the camp,
  /// where a bright gem would throw one over who holds it.
  Atmosphere ShaftLight() const;

 private:
  struct Gate {
    Vector3 at{0.0f, 0.0f, 0.0f};
    Color light = WHITE;
    float risen = 0.0f;
    float rising = 0.0f;
    float lit = 0.0f;
    float wait = 0.0f;
  };

  struct Standing {
    Figure figure;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float formed = 0.0f;
    float wait = 0.0f;
    bool walking = false;
  };

  struct Pose {
    Vector3 at;
    Vector3 look;
    float fovy;
  };

  void MoveGates(const LoginView& view, float seconds);
  void MoveCharacters(const LoginView& view, float seconds);
  void Stand(Figure figure, Vector3 to, float yaw, float wait, float seconds);
  Pose PoseAt(float along) const;
  void MoveCamera(const LoginView& view, float seconds, float aspect);
  void Locate(const LoginView& view, float width, float height);
  void DrawMist() const;
  void DrawGates() const;
  void DrawEmbers() const;

  bool Rides(const Figure& figure) const;

  Renderer& renderer_;
  ItemTable items_;
  Terrain terrain_;
  Volcano volcano_;
  Arch arch_;
  Shader shader_;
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
  float aspect_ = 16.0f / 9.0f;
  Camera3D camera_{};
  LoginSpots spots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
