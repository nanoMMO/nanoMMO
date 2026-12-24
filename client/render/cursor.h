#ifndef NANOMMO_CLIENT_RENDER_CURSOR_H_
#define NANOMMO_CLIENT_RENDER_CURSOR_H_

namespace nanommo {

enum class Pointing { kNothing, kNpc, kMonster, kItem, kGate, kTerminal };

class Cursor {
 public:
  /// Call after the GUI is built, since ImGui's cursor has priority.
  void Update(Pointing pointing);

 private:
  int shown_ = -1;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CURSOR_H_
