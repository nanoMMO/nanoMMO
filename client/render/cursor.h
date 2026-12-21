#ifndef NANOMMO_CLIENT_RENDER_CURSOR_H_
#define NANOMMO_CLIENT_RENDER_CURSOR_H_

namespace nanommo {

/// What the mouse is over in the world.
enum class Pointing { kNothing, kNpc, kMonster, kItem };

/// Call it once the GUI is built, which leaves the cursor to us.
void UpdateCursor(Pointing pointing);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CURSOR_H_
