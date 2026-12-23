#ifndef NANOMMO_CLIENT_RENDER_CURSOR_H_
#define NANOMMO_CLIENT_RENDER_CURSOR_H_

namespace nanommo {

enum class Pointing { kNothing, kNpc, kMonster, kItem, kGate, kTerminal };

/// Call after the GUI is built, since ImGui's cursor has priority.
void UpdateCursor(Pointing pointing);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CURSOR_H_
