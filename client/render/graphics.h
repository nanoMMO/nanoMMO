#ifndef NANOMMO_CLIENT_RENDER_GRAPHICS_H_
#define NANOMMO_CLIENT_RENDER_GRAPHICS_H_

namespace nanommo {

/// How thick the grass stands and how far it goes.
enum class GrassDetail { kOff, kLow, kMedium, kHigh };

/// How the world looks, as the player sets it in the settings window.
struct GraphicsSettings {
  bool bloom = true;
  /// FXAA.
  bool antialias = true;
  /// Off, it's always the land's day.
  bool day_night = true;
  /// Off, the sky is always clear.
  bool weather = true;
  /// Off, a figure has a dark patch under it.
  bool shadows = true;
  /// Phones and the browser start without these, which cost more than the rest.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  bool light_shafts = false;
  bool soft_light = false;
  bool reflections = false;
#else
  bool light_shafts = true;
  bool soft_light = true;
  bool reflections = true;
#endif

  /// Phones and the browser start with less of it.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  GrassDetail grass = GrassDetail::kLow;
#else
  GrassDetail grass = GrassDetail::kHigh;
#endif

  /// From 0 to 1, the darkening and color split of a heavy blow.
  float heavy_blows = 1.0f;

  /// The world's look, by its place in Styles(), with the game's own at 0.
  int style = 0;

  bool operator==(const GraphicsSettings&) const = default;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
