#ifndef NANOMMO_COMMON_PROTOCOL_MESSAGES_H_
#define NANOMMO_COMMON_PROTOCOL_MESSAGES_H_

#include <concepts>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Fills $0 to $9, or empties one without an arg. $$ is a dollar.
std::string Fill(std::string_view text, std::span<const std::string> args);

/// An arg for the client to translate, with its English for logs and tests.
struct Part {
  protocol::Arg arg;
  std::string english;
};

/// A message for the client to translate, with its English for logs and tests.
struct Sentence {
  protocol::Message message;
  std::string english;
};

Part Number(uint64_t number);

/// Stays as it is in all languages.
Part Name(std::string_view name);

/// "Bone", or with a count "a Bone", "an Ash Blade" or "3 Bones".
Part Of(const items::Item& item, uint32_t count = 0);

/// "something" for an item the table doesn't have.
Part Of(const ItemTable& items, uint32_t item, uint32_t count);

/// "Skeleton", or with a count "3 Skeletons".
Part Of(const monsters::Kind& kind, uint32_t count = 0);

Part Of(const npcs::Kind& kind);
Part Of(const quests::Quest& quest);
Part Of(const skills::Skill& skill);
Part Of(const factions::Faction& faction);
Part Of(const campus::Point& point);
Part Of(items::Slot slot);

/// A sentence inside another, translated on its own.
Part Of(Sentence phrase);

/// The English for one and for more, such as "a Bone" and "$0 Bones".
std::pair<std::string, std::string> Counted(const items::Item& item);
std::pair<std::string, std::string> Counted(const monsters::Kind& kind);

namespace messages_internal {

inline Part ToPart(Part part) { return part; }
inline Part ToPart(Sentence phrase) { return Of(std::move(phrase)); }
inline Part ToPart(std::integral auto number) {
  return Number(static_cast<uint64_t>(number));
}

Sentence Make(std::string_view one, std::string_view many, uint64_t count,
              std::vector<Part> parts);

}  // namespace messages_internal

/// Takes a part per placeholder in order. The translations' template finds it.
template <typename... Parts>
Sentence Msg(std::string_view text, Parts... parts) {
  return messages_internal::Make(
      text, "", 0, {messages_internal::ToPart(std::move(parts))...});
}

/// A plural, by its English for one and for other counts.
template <typename... Parts>
Sentence MsgN(std::string_view one, std::string_view many, uint64_t count,
              Parts... parts) {
  return messages_internal::Make(
      one, many, count, {messages_internal::ToPart(std::move(parts))...});
}

/// A status with the sentence as its payload.
absl::Status Refusal(absl::StatusCode code, const Sentence& why);

/// A Refusal's sentence, or the status's message as it is.
Sentence SentenceOf(const absl::Status& status);

/// As a client shows the message in English, for tests.
std::string English(const protocol::Message& message, const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_MESSAGES_H_
