#ifndef NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
#define NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/renderer.h"
#include "common/content/content.h"
#include "common/content/items.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Input of the 3D scene from the login UI.
struct LoginView {
  /// Whether the camera is at the characters, else it looks at the town.
  bool close = false;
  std::vector<Figure> characters;
  uint32_t picked = 0;
  /// The new character, who stands in front of the others.
  std::optional<Figure> draft;
  /// Rotation of the character in front in radians.
  float turn = 0.0f;
};

/// Projected position of a character for the UI. Points.
struct LoginSpot {
  Vector2 top{0.0f, 0.0f};
  Vector2 foot{0.0f, 0.0f};
  /// Half width.
  float half = 0.0f;
  /// Visibility, [0, 1].
  float shown = 0.0f;
};

/// Same order as LoginView::characters.
using LoginSpots = std::vector<LoginSpot>;

/// Where the characters stand outside a town gate, and the two cameras.
struct LoginStage {
  /// Ground position of the character in front.
  Vector3 at{0.0f, 0.0f, 0.0f};
  /// Unit vectors on the ground. ahead points from the camera to the town.
  Vector3 ahead{0.0f, 0.0f, -1.0f};
  Vector3 right{1.0f, 0.0f, 0.0f};

  /// close is 0 for the view of the town and 1 for the characters.
  Camera3D CameraAt(float close, float aspect) const;
  /// Ground position in meters from `at`.
  Vector3 Spot(const Terrain& terrain, float across, float behind) const;
};

/// Computed from the wall and the south gate of the terrain's town.
LoginStage LoginStageOf(const Terrain& terrain);

/// Evening outside the town, behind the login screens. Drives the world's
/// Renderer with the terrain it already has, and clears it in the destructor.
class LoginScene {
 public:
  /// Seed of the terrain, the default of NANOMMO_WORLD_SEED.
  static constexpr uint32_t kSeed = 1;
  /// Index into Lands(). The first one, where new players start.
  static constexpr int kLand = 0;
  /// Idle of data/rig.txtpb that the characters hold, upright and free of
  /// their hands.
  static constexpr std::string_view kPose = "feet apart";

  LoginScene(Renderer& renderer, const Content& content,
             const Terrain& terrain);
  ~LoginScene();

  LoginScene(const LoginScene&) = delete;
  LoginScene& operator=(const LoginScene&) = delete;

  /// width and height are in points.
  void Update(const LoginView& view, float seconds, float width, float height);

  const LoginSpots& spots() const { return spots_; }
  /// Where the sounds are heard.
  Vector3 here() const { return stage_.at; }

 private:
  struct Standing {
    Figure figure;
    Vector3 at{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float formed = 0.0f;
    /// Index of the place it stands at. 0 is in front.
    int place = 0;
  };

  void MoveCharacters(const LoginView& view, float seconds);
  void Stand(Figure figure, int place, float turn, float seconds);
  void MoveCamera(const LoginView& view, float seconds, float aspect);
  void Locate(const LoginView& view, float width, float height);
  bool Rides(const Figure& figure) const;

  Renderer& renderer_;
  const Terrain& terrain_;
  ItemTable items_;
  LoginStage stage_;
  std::map<uint32_t, Standing> standing_;
  float clock_ = 0.0f;
  bool placed_ = false;
  /// `close` of LoginStage::CameraAt(), eased. leading_ is the first of two
  /// stages of smoothing.
  float close_ = 0.0f;
  float leading_ = 0.0f;
  Camera3D camera_{};
  LoginSpots spots_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOGIN_SCENE_H_
