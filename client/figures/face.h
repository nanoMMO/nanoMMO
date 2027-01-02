#ifndef NANOMMO_CLIENT_FIGURES_FACE_H_
#define NANOMMO_CLIENT_FIGURES_FACE_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "common/content/figures.h"
#include "common/content/figures.pb.h"

namespace nanommo {

/// A convex polygon on the face, clockwise from the front.
struct FacePiece {
  std::vector<Vector2> outline;
  /// 0xRRGGBBAA. Multiplied by the color of the skin.
  uint32_t color = 0;
  bool line = false;
};

/// The left eye with the lines, from the middle of the eye, in radii of the
/// head's ball with +x away from the nose. Empty for a pick without eyes.
///
///     _____---- brow, `from` is the end by the nose
///      .---.
///      |___|    eye
///      -----    under
std::vector<FacePiece> EyePieces(const figures::Figures& figures,
                                 const FacePick& pick);

/// From the middle of the mouth with +x to the left, cut in two at the middle
/// of the face. The left half comes first. Empty for a face without a mouth.
std::vector<FacePiece> MouthPieces(const figures::Figures& figures,
                                   const FacePick& pick);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FACE_H_
