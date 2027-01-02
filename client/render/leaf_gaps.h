#ifndef NANOMMO_CLIENT_RENDER_LEAF_GAPS_H_
#define NANOMMO_CLIENT_RENDER_LEAF_GAPS_H_

#include <vector>

#include <raylib.h>

namespace nanommo {

/// The gaps between the leaves of a crown, through which light falls into the
/// shadow map. A picture that repeats over the land, 4 cm to a texel.
///
/// land_depth.frag opens a gap where the picture is over a limit. The limit
/// falls toward the rim of a crown.
class LeafGaps {
 public:
  /// Texels. land_depth.frag has the same number in meters.
  static constexpr int kSide = 512;

  LeafGaps();
  ~LeafGaps();

  LeafGaps(const LeafGaps&) = delete;
  LeafGaps& operator=(const LeafGaps&) = delete;

  /// The rows of the picture, a byte each texel.
  static std::vector<unsigned char> Drawn();

  const Texture2D& texture() const { return texture_; }

 private:
  Texture2D texture_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LEAF_GAPS_H_
