#ifndef NANOMMO_CLIENT_RENDER_GRAPHICS_H_
#define NANOMMO_CLIENT_RENDER_GRAPHICS_H_

#include <array>
#include <limits>
#include <optional>

#include "client/platform/machine.h"

namespace nanommo {

/// Density and draw distance of the grass.
enum class GrassDetail { kLow, kHigh };

/// Density and draw distance of the leaves on trees. Crowns without them are
/// their plain faces.
enum class LeafDetail { kNone, kLow, kHigh };

/// What the renderer draws. Quality sets all of it but the resolution, and the
/// stats for nerds turn single parts off.
struct Drawing {
  bool bloom = true;
  bool antialias = true;
  /// Off draws a dark disc below figures instead.
  bool shadows = true;
  bool light_shafts = true;
  bool soft_light = true;
  bool reflections = true;
  GrassDetail grass = GrassDetail::kHigh;
  LeafDetail leaves = LeafDetail::kHigh;
  /// Where the fog of a land is full at most, in meters. What's past it isn't
  /// drawn.
  float sight = std::numeric_limits<float>::infinity();
  /// Of the window along a side, for the world without the interface.
  float resolution = 1.0f;

  bool operator==(const Drawing&) const = default;
};

enum class Quality { kLow, kMedium, kHigh };

/// Choices of the settings. The resolution is a share of the window's pixels
/// along a side, and the frame rate the most frames per second.
inline constexpr std::array<float, 6> kResolutions = {0.5f, 0.6f, 0.7f,
                                                      0.8f, 0.9f, 1.0f};
inline constexpr std::array<int, 2> kFrameRates = {30, 60};

/// Graphics options of the settings tab and of the login screen.
struct GraphicsSettings {
  Quality quality = Quality::kHigh;
  /// Of kResolutions.
  float resolution = 1.0f;
  /// Of kFrameRates.
  int frame_rate = 60;
  /// Machine::density that the resolution was chosen at.
  float density = 1.0f;

  /// Who chose the three above. The client's pick may go lower while it
  /// plays, see SlowFrames.
  enum class By { kNobody, kClient, kPlayer };
  By by = By::kNobody;

  /// Strength of the vignette, chromatic aberration and camera shake of heavy
  /// hits, [0, 1].
  float heavy_blows = 1.0f;

  /// Follows the window, see FullScreenSetting.
  bool full_screen = false;

  bool operator==(const GraphicsSettings&) const = default;
};

Drawing DrawingOf(const GraphicsSettings& graphics);

/// Shares of what moves or lights up the whole picture, [0, 1].
struct ScreenMotion {
  /// The shake, the flash and the split colors of a heavy blow.
  float blows = 1.0f;
  /// The camera's way in and out during a skill.
  float zoom = 1.0f;
  /// The light of a storm. Its thunder and its rain stay.
  float lightning = 1.0f;

  bool operator==(const ScreenMotion&) const = default;
};

/// less turns all of it off, whatever the graphics say.
ScreenMotion MotionOf(const GraphicsSettings& graphics, bool less);

/// The client's pick for a machine that nobody has chosen for.
///
/// ```
///   software rendering                 Low      50%   30 fps
///   small boards, older phones         Low      60%   30 fps
///   a page with 4 GiB or 2 cores       Low      80%   60 fps
///   pages, phones, integrated GPUs     Medium  100%   60 fps
///   the others                         High    100%   60 fps
/// ```
///
/// On a dense screen a page whose GPU isn't a fast one lowers the resolution of
/// the world, at two pixels per point to 1.4 on Medium and about one on Low.
GraphicsSettings GraphicsFor(const Machine& machine);

/// Settings of an earlier visit for the density of this one. The client picks
/// again, and a choice of the player keeps its pixels per point.
GraphicsSettings AtDensityOf(const Machine& machine,
                             const GraphicsSettings& graphics);

/// One step down, of the quality first, then of the resolution and at last of
/// the frame rate. nullopt at the lowest.
std::optional<GraphicsSettings> Lower(const GraphicsSettings& graphics);

/// Finds that a machine can't keep up with its settings.
class SlowFrames {
 public:
  /// Takes a frame and returns true at the end of a stretch that was slow as a
  /// whole. Single long frames, such as for a land that loads, start it again.
  bool Take(float seconds, int frame_rate);

  void Restart() { *this = {}; }

 private:
  float passed_ = 0.0f;
  int frames_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
