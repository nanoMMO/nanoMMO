#ifndef NANOMMO_CLIENT_RENDER_CURSOR_H_
#define NANOMMO_CLIENT_RENDER_CURSOR_H_

namespace nanommo {

/// What the mouse is over in the world.
enum class Pointing { kNothing, kNpc, kMonster, kItem };

/// Sets the frame's mouse cursor, the GUI's own over the GUI, a hand on someone
/// to talk to or an item, and a crosshair on a monster. The GUI leaves the
/// cursor to us (see Gui), which is why this runs once the GUI is built.
void UpdateCursor(Pointing pointing);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CURSOR_H_
