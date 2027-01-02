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

/// Replaces $0 to $9 with args, and removes those out of range. $$ is a dollar.
std::string Fill(std::string_view text, std::span<const std::string> args);

/// Argument of a translatable message, with the English for logs and tests.
struct Part {
  protocol::Arg arg;
  std::string english;
};

/// Translatable message, with the English for logs and tests.
struct Sentence {
  protocol::Message message;
  std::string english;
};

Part Number(uint64_t number);

/// Not translated.
Part Name(std::string_view name);

/// "Bone", or with a count "a Bone", "an Ash Blade" or "3 Bones".
Part Of(const items::Item& item, uint32_t count = 0);

/// "something" if the table doesn't have the item.
Part Of(const ItemTable& items, uint32_t item, uint32_t count);

/// "Skeleton", or with a count "3 Skeletons".
Part Of(const monsters::Kind& kind, uint32_t count = 0);

Part Of(const npcs::Kind& kind);
Part Of(const quests::Quest& quest);
Part Of(const skills::Skill& skill);
Part Of(const factions::Faction& faction);
Part Of(const campus::Point& point);
Part Of(const resources::Resource& resource);
Part Of(items::Slot slot);

/// Nested message, translated separately.
Part Of(Sentence phrase);

/// Singular and plural forms, such as "a Bone" and "$0 Bones".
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

/// One part per placeholder, in order. scripts/po.py extracts text for gettext.
template <typename... Parts>
Sentence Msg(std::string_view text, Parts... parts) {
  return messages_internal::Make(
      text, "", 0, {messages_internal::ToPart(std::move(parts))...});
}

/// Plural form, chosen by count.
template <typename... Parts>
Sentence MsgN(std::string_view one, std::string_view many, uint64_t count,
              Parts... parts) {
  return messages_internal::Make(
      one, many, count, {messages_internal::ToPart(std::move(parts))...});
}

/// Status that carries the message as payload.
absl::Status Refusal(absl::StatusCode code, const Sentence& why);

/// Payload of a Refusal, or the plain status message.
Sentence SentenceOf(const absl::Status& status);

/// Guild that proposes a war in this line of guild chat, or empty.
std::string AsksToWar(const protocol::Chat& line);

/// Player who asks for a trade in this line of the chat, or empty.
std::string AsksToTrade(const protocol::Chat& line);

/// Renders a message in English, for tests.
std::string English(const protocol::Message& message, const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_MESSAGES_H_
