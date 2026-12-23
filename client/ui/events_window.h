#ifndef NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_
#define NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_

#include <deque>

#include "client/platform/touch.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// System messages such as loot. Emotes nearby are chat.
bool IsEvent(const protocol::Chat& line);

/// Right-aligned in the window if right is true.
void DrawEvent(const protocol::Chat& line, const Content& content,
               bool right = false);

void BuildEvents(const std::deque<protocol::Chat>& lines,
                 const Content& content, const Box& place, bool* open);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_
