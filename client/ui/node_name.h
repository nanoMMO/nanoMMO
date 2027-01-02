#ifndef NANOMMO_CLIENT_UI_NODE_NAME_H_
#define NANOMMO_CLIENT_UI_NODE_NAME_H_

#include <string>

#include <raylib.h>

namespace nanommo {

/// Over a plant or a crystal that can be harvested, in the letters of
/// DrawDropNames().
struct NodeName {
  /// Top of the node in the world.
  Vector3 top{};
  std::string name;
  /// A smaller line under the name, such as "Mining, level 1". May be empty.
  std::string note;
  /// Puts the F key before the name.
  bool key = false;
  /// From 0 to 1.
  float shown = 1.0f;
};

void DrawNodeName(const NodeName& node, const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_NODE_NAME_H_
