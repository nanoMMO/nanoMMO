#ifndef NANOMMO_SERVER_WORLD_STORIES_H_
#define NANOMMO_SERVER_WORLD_STORIES_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nanommo {

constexpr std::size_t kStoryWords = 3;

/// mvGPT's prompt format, "Words: dragon, castle, gold\nStory:".
std::optional<std::string> StoryPrompt(std::string_view words);

/// Lines of up to kMaxChatLength bytes, split after sentences where possible.
std::vector<std::string> StoryLines(std::string_view story);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STORIES_H_
