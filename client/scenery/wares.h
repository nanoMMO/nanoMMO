#ifndef NANOMMO_CLIENT_SCENERY_WARES_H_
#define NANOMMO_CLIENT_SCENERY_WARES_H_

#include <cstdint>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/carpentry.h"

namespace nanommo {

/// Builds at a place in a building, x along a wall to the right of someone who
/// faces it from the room, y up and z out of the wall. Meters.
class WallSpot {
 public:
  /// `quarter` is the wall's, as in Side, and `seed` that of the details.
  WallSpot(const Carpenter& carpenter, Vector3 at, int quarter, uint32_t seed);

  /// A place at the same wall with another seed.
  WallSpot Beside(float x, float y, float z, int index) const;

  Vector3 At(float x, float y, float z) const;
  /// From 0 to 1.
  float Dice(int i, int die) const;
  int quarter() const { return quarter_; }

  void Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
           Color color) const;
  void Box(std::vector<Face>& faces, Vector3 low, Vector3 high, Color sides,
           Color top) const;
  /// See Carpenter::Turned(), round the middle of the place.
  void Turned(std::vector<Face>& faces, const std::vector<Vector2>& rings,
              int sides, Color color, Color top) const;

 private:
  const Carpenter& carpenter_;
  Vector3 at_;
  int quarter_ = 0;
  uint32_t seed_ = 0;
};

/// A stave barrel that stands. The hoops can go in a list for what shows up
/// close.
void AddBarrel(const Carpenter& carpenter, std::vector<Face>& staves,
               std::vector<Face>& hoops, Vector3 at, float radius, float tall,
               Color wood);

void AddSack(const Carpenter& carpenter, std::vector<Face>& cloth,
             std::vector<Face>& string, Vector3 at, float radius, float tall,
             Color color);

/// Spines in a row from x = 0 on, with gaps and piles in between. `room` is the
/// height up to the next board.
void AddBooks(const WallSpot& spot, std::vector<Face>& faces, float wide,
              float room);
/// Books that lie on one another.
void AddPile(const WallSpot& spot, std::vector<Face>& faces, int count);
/// It lies open, with the spine out of the wall.
void AddOpenBook(const WallSpot& spot, std::vector<Face>& faces, Color cover);
void AddBottle(const WallSpot& spot, std::vector<Face>& faces, float tall);
void AddLoaf(const WallSpot& spot, std::vector<Face>& faces, float radius);
/// Two boots, with their toes out of the wall.
void AddBoots(const WallSpot& spot, std::vector<Face>& faces);
/// A jar with a lid, a pile of plates or a mug by the seed of the spot.
void AddCrockery(const WallSpot& spot, std::vector<Face>& faces);
void AddMug(const WallSpot& spot, std::vector<Face>& faces);
/// It lies on one side along the wall.
void AddFish(const WallSpot& spot, std::vector<Face>& faces, float half);
void AddCandle(const WallSpot& spot, std::vector<Face>& faces);
/// In a clay pot, `tall` with the leaves.
void AddPotPlant(const WallSpot& spot, std::vector<Face>& faces, float radius,
                 float tall);
/// Split wood in rows along the wall, up to `high`.
void AddLogs(const WallSpot& spot, std::vector<Face>& faces, float half,
             float deep, float high);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WARES_H_
