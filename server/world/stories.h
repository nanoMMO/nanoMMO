#ifndef NANOMMO_SERVER_WORLD_STORIES_H_
#define NANOMMO_SERVER_WORLD_STORIES_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nanommo {

/// How many words mvGPT learned to write a story from.
constexpr std::size_t kStoryWords = 3;

/// mvGPT's prompt for a story with the words in it, the way it learned them:
/// "Words: dragon, castle, gold\nStory:". It takes the first kStoryWords
/// words, split at spaces and commas, in lowercase. Nothing if there are none.
std::optional<std::string> StoryPrompt(std::string_view words);

/// The story as chat lines of up to kMaxChatLength bytes, broken after the last
/// sentence that fits or between words, cutting an overlong word. A story cut
/// off by its token limit ends at its last full sentence.
std::vector<std::string> StoryLines(std::string_view story);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STORIES_H_
