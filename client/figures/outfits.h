#ifndef NANOMMO_CLIENT_FIGURES_OUTFITS_H_
#define NANOMMO_CLIENT_FIGURES_OUTFITS_H_

#include <array>
#include <map>
#include <tuple>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// A mesh on bones, with a corner that faces share kept once.
struct Skinned {
  std::vector<Vector3> points;
  std::vector<Vector3> normals;
  std::vector<Color> colors;
  std::vector<std::array<unsigned char, 4>> bones;
  std::vector<Vector4> weights;
  /// Which corner of the faces each is, from 0 to 2.
  std::vector<unsigned char> nths;
  /// As corner_marks.h has them.
  std::vector<unsigned char> marks;
  /// A rounded normal and a color among the neighbors, as PackRounded in
  /// triangles.h packs them, or empty for a mesh without them.
  std::vector<Vector2> rounded;
  std::vector<unsigned int> faces;
};

Skinned Weld(const Mesh& mesh);

/// What figures wear, each outfit in one mesh with the colors in it, which
/// takes one draw call for the lot.
class Outfits {
 public:
  struct Part {
    const Mesh* mesh = nullptr;
    Color color = WHITE;
    /// For a mesh without marks. Off for the skin and the hair of a person.
    bool worn = false;
  };

  Outfits() = default;
  ~Outfits();

  Outfits(const Outfits&) = delete;
  Outfits& operator=(const Outfits&) = delete;

  const Mesh& Of(const std::vector<Part>& parts);

 private:
  struct Outfit {
    Mesh mesh{};
    int drawn = 0;
  };

  std::map<unsigned int, Skinned> parts_;
  /// By the array, the color and the wear of each part.
  std::map<std::vector<std::tuple<unsigned int, unsigned int, bool>>, Outfit>
      outfits_;
  int drawn_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_OUTFITS_H_
