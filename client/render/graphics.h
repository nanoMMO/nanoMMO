#ifndef NANOMMO_CLIENT_RENDER_GRAPHICS_H_
#define NANOMMO_CLIENT_RENDER_GRAPHICS_H_

namespace nanommo {

/// Density and draw distance of the grass.
enum class GrassDetail { kOff, kLow, kMedium, kHigh };

/// Poses a second of the figures. On twos and threes are terms of drawn
/// animation for 12 and 8, with two or three frames of film to a drawing.
enum class Poses { kSmooth, kOnTwos, kOnThrees };

/// Graphics options of the settings window.
struct GraphicsSettings {
  bool bloom = true;
  bool antialias = true;
  /// Off fixes the time to midday.
  bool day_night = true;
  /// Off keeps clear weather.
  bool weather = true;
  /// Off draws a dark disc below figures instead.
  bool shadows = true;
  /// Off by default on phones and in the browser for performance.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  bool light_shafts = false;
  bool soft_light = false;
  bool reflections = false;
#else
  bool light_shafts = true;
  bool soft_light = true;
  bool reflections = true;
#endif

  /// Lower default on phones and in the browser.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  GrassDetail grass = GrassDetail::kLow;
#else
  GrassDetail grass = GrassDetail::kHigh;
#endif

  /// Strength of the vignette, chromatic aberration and camera shake of heavy
  /// hits, [0, 1].
  float heavy_blows = 1.0f;

  /// Index into Styles(). The default is Woodblock print.
  int style = 4;

  Poses poses = Poses::kOnTwos;

  bool operator==(const GraphicsSettings&) const = default;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
