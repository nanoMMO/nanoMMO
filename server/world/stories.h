#ifndef NANOMMO_SERVER_WORLD_STORIES_H_
#define NANOMMO_SERVER_WORLD_STORIES_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nanommo {

constexpr std::size_t kStoryWords = 3;

/// In mvGPT's format, "Words: dragon, castle, gold\nStory:".
std::optional<std::string> StoryPrompt(std::string_view words);

/// Broken after sentences where they fit in kMaxChatLength bytes.
std::vector<std::string> StoryLines(std::string_view story);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STORIES_H_
