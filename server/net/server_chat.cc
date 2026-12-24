#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/chat.h"
#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/interest.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/weather.h"

namespace nanommo {

void Server::Say(uint32_t id, const std::string& text, const items::Stack& link,
                 bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("said");
  protocol::Chat* line = chat_.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  line->set_at(UnixMs() / 1000);
  LOG(INFO) << line->name() << ": " << line->text();
  if (chat_log_ != nullptr) {
    if (const absl::Status kept = chat_log_->Keep(name_, *line); !kept.ok()) {
      LOG(ERROR) << "couldn't keep a line of chat: " << kept;
    }
  }
}

void Server::Whisper(uint32_t id, const protocol::Whisper& whisper,
                     const items::Stack& link, bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(whisper.text());
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  const uint32_t heard = PlayerNamed(whisper.name());
  if (heard == 0) {
    const absl::StatusOr<std::string> named =
        chat_log_ != nullptr ? players_.NameOf(name_, whisper.name())
                             : absl::NotFoundError("no chat log");
    if (!named.ok()) {
      metrics_.AddChatLine("refused");
      Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)),
             protocol::CHANNEL_WHISPER);
      return;
    }
    protocol::Chat line;
    line.set_name(WorldOf(id)->players().at(id).name);
    line.set_text(*clean);
    line.set_channel(protocol::CHANNEL_WHISPER);
    line.set_at(UnixMs() / 1000);
    if (linked->item() != 0) {
      *line.mutable_item() = *linked;
    }
    if (mark) {
      Mark(id, line);
    }
    if (const absl::Status waits = chat_log_->Wait(name_, *named, line);
        !waits.ok()) {
      LOG(ERROR) << "couldn't keep a whisper: " << waits;
      Refuse(id, Msg("That didn't work. Try again."));
      return;
    }
    metrics_.AddChatLine("whispered");
    protocol::World said;
    *said.add_chat() = line;
    said.mutable_chat(0)->set_to(*named);
    sessions_.at(id)->Send(Frame(said));
    Notify(id,
           Msg("$0 is offline, and reads your whisper on logging in, within a "
               "day.",
               Name(*named)),
           protocol::CHANNEL_WHISPER);
    LOG(INFO) << line.name() << " whispered to " << *named << ", offline";
    return;
  }
  metrics_.AddChatLine("whispered");
  const std::string& from = WorldOf(id)->players().at(id).name;
  const std::string& to = WorldOf(heard)->players().at(heard).name;
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(from);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_WHISPER);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  sessions_.at(heard)->Send(Frame(said));
  line->set_to(to);
  sessions_.at(id)->Send(Frame(said));
  // Log the names but not the text, since whispers are private.
  LOG(INFO) << from << " whispered to " << to;
}

void Server::SayNearby(uint32_t id, const std::string& text,
                       const items::Stack& link, bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("nearby");
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_NEARBY);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  LOG(INFO) << "(nearby) " << line->name() << ": " << line->text();
  SendNearby(id, said);
}

void Server::Mark(uint32_t id, protocol::Chat& line) {
  const Player& player = WorldOf(id)->players().at(id);
  protocol::Mark* mark = line.mutable_mark();
  mark->set_land(static_cast<uint32_t>(player.land));
  mark->set_x(player.x.metres());
  mark->set_z(player.z.metres());
}

void Server::Emote(uint32_t id, uint32_t emote) {
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> struck = WorldOf(id)->Emote(id, emote);
  if (!struck.ok()) {
    Refuse(id, SentenceOf(struck.status()));
    return;
  }
  protocol::World told;
  protocol::Chat* line = told.add_chat();
  *line->mutable_message() = struck->message;
  line->set_channel(protocol::CHANNEL_NEARBY);
  LOG(INFO) << "(nearby) " << struck->english;
  SendNearby(id, told);
}

void Server::Roll(uint32_t id, uint32_t most) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> rolled = WorldOf(id)->Roll(id, most);
  if (!rolled.ok()) {
    Refuse(id, SentenceOf(rolled.status()));
    return;
  }
  metrics_.AddChatLine("rolled");
  protocol::World told;
  protocol::Chat* line = told.add_chat();
  *line->mutable_message() = rolled->message;
  line->set_channel(protocol::CHANNEL_NEARBY);
  LOG(INFO) << "(nearby) " << rolled->english;
  SendNearby(id, told);
}

void Server::SendNearby(uint32_t id, const protocol::World& told) {
  const World& land = *WorldOf(id);
  const Player& from = land.players().at(id);
  const auto bytes =
      std::make_shared<const std::string>(told.SerializeAsString());
  const Cell cell = CellOf(from.x, from.z);
  for (const auto& [other, player] : land.players()) {
    if (sessions_.contains(other) && Near(CellOf(player.x, player.z), cell)) {
      metrics_.AddBytesSent(kHeaderSize + bytes->size());
      sessions_.at(other)->Send(bytes, {});
    }
  }
}

std::optional<items::Stack> Server::Linked(uint32_t id,
                                           const items::Stack& link) {
  if (link.item() == 0) {
    return items::Stack();
  }
  const protocol::Inventory& held =
      WorldOf(id)->players().at(id).inventory.items();
  for (const auto* slots : {&held.bag(), &held.worn()}) {
    for (const auto& [slot, stack] : *slots) {
      if (stack.item() == link.item() && stack.serial() == link.serial()) {
        items::Stack shown = stack;
        shown.clear_count();
        return shown;
      }
    }
  }
  Refuse(id, Msg("You don't have that item, so nobody heard that."));
  return std::nullopt;
}

bool Server::Muted(uint32_t id) {
  const auto mute = mutes_.find(id);
  const auto now = std::chrono::steady_clock::now();
  if (mute == mutes_.end() || mute->second <= now) {
    return false;
  }
  const auto minutes =
      std::chrono::ceil<std::chrono::minutes>(mute->second - now).count();
  metrics_.AddChatLine("refused");
  Refuse(id, MsgN("You're muted for $0 more minute.",
                  "You're muted for $0 more minutes.", minutes, minutes));
  return true;
}

void Server::GuildSay(uint32_t id, const std::string& text,
                      const items::Stack& link, bool mark) {
  const auto member = members_.find(id);
  if (member == members_.end()) {
    Refuse(id, Msg("You're in no guild."));
    return;
  }
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("said");
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_GUILD);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  line->set_at(UnixMs() / 1000);
  LOG(INFO) << "[" << member->second.name << "] " << line->name() << ": "
            << line->text();
  if (chat_log_ != nullptr) {
    if (const absl::Status kept =
            chat_log_->Keep(name_, *line, member->second.guild);
        !kept.ok()) {
      LOG(ERROR) << "couldn't keep a line of guild chat: " << kept;
    }
  }
  const auto bytes =
      std::make_shared<const std::string>(said.SerializeAsString());
  for (const auto& [other, membership] : members_) {
    if (membership.guild == member->second.guild) {
      metrics_.AddBytesSent(kHeaderSize + bytes->size());
      sessions_.at(other)->Send(bytes, {});
    }
  }
}

void Server::SendEarlier(uint32_t id) {
  if (chat_log_ == nullptr) {
    return;
  }
  absl::StatusOr<std::vector<protocol::Chat>> earlier =
      chat_log_->Earlier(name_);
  if (const auto member = members_.find(id);
      earlier.ok() && member != members_.end()) {
    absl::StatusOr<std::vector<protocol::Chat>> guild =
        chat_log_->Earlier(name_, member->second.guild);
    if (guild.ok()) {
      earlier->insert(earlier->end(), guild->begin(), guild->end());
      std::ranges::stable_sort(*earlier, {}, &protocol::Chat::at);
    }
  }
  protocol::World told;
  if (earlier.ok()) {
    for (protocol::Chat& line : *earlier) {
      line.set_earlier(true);
      *told.add_chat() = std::move(line);
    }
  } else {
    LOG(ERROR) << "couldn't read the chat's last lines: " << earlier.status();
  }
  const std::string& name = WorldOf(id)->players().at(id).name;
  const absl::StatusOr<std::vector<protocol::Chat>> waiting =
      chat_log_->TakeWaiting(name_, name);
  if (waiting.ok()) {
    for (const protocol::Chat& line : *waiting) {
      *told.add_chat() = line;
    }
  } else {
    LOG(ERROR) << "couldn't read the whispers waiting for player " << id << ": "
               << waiting.status();
  }
  if (told.chat_size() > 0) {
    sessions_.at(id)->Send(Frame(told));
  }
}

void Server::SendChat() {
  ZoneScoped;
  if (chat_.chat().empty()) {
    return;
  }
  const auto bytes =
      std::make_shared<const std::string>(chat_.SerializeAsString());
  for (const auto& [id, session] : sessions_) {
    metrics_.AddBytesSent(kHeaderSize + bytes->size());
    session->Send(bytes, {});
  }
  chat_.Clear();
}

}  // namespace nanommo
