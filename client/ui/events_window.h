#ifndef NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_
#define NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_

#include <deque>

#include "client/platform/touch.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Whether a line is one of the game's events, which come from nobody, such as
/// what a monster dropped. What a player nearby does, in an emote, is chat.
bool IsEvent(const protocol::Chat& line);

/// Draws an event in the language in use, in the colour of its kind, for the
/// events window and for the chat while it shows them.
void DrawEvent(const protocol::Chat& line, const Content& content);

/// The game's events among the lines, in their place, faded while the pointer
/// is away from them, as the chat is. Its close button turns open off.
void BuildEvents(const std::deque<protocol::Chat>& lines,
                 const Content& content, const Box& place, bool* open);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_EVENTS_WINDOW_H_
