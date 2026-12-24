#include "server/net/chat_service.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/chat.h"
#include "common/protocol/messages.h"
#include "server/net/interest.h"
#include "server/world/weather.h"

namespace nanommo {

ChatService::ChatService(std::string world, ChatLog* log,
                         StorageThread& storage, Copies& copies,
                         Clients& clients, GuildService& guilds,
                         Metrics& metrics)
    : world_(std::move(world)),
      log_(log),
      storage_(storage),
      copies_(copies),
      clients_(clients),
      guilds_(guilds),
      metrics_(metrics) {}

void ChatService::Act(uint32_t id, const protocol::Input& input) {
  if (!input.say().empty()) {
    Say(id, input);
  }
  if (input.has_whisper()) {
    Whisper(id, input);
  }
  if (!input.nearby().empty()) {
    SayNearby(id, input);
  }
  if (input.emote() != 0) {
    Emote(id, input.emote());
  }
  if (input.roll() != 0) {
    Roll(id, input.roll());
  }
}

std::optional<protocol::Chat> ChatService::Compose(uint32_t id,
                                                   const std::string& text,
                                                   const protocol::Input& input,
                                                   protocol::Channel channel) {
  if (Muted(id)) {
    return std::nullopt;
  }
  if (!clients_.Allow(id, Limit::kChat)) {
    metrics_.AddChatLine("refused");
    clients_.Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return std::nullopt;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, input.link());
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return std::nullopt;
  }
  const Player& player = copies_.PlayerOf(id);
  protocol::Chat line;
  line.set_name(player.name);
  line.set_text(*clean);
  line.set_channel(channel);
  if (linked->item() != 0) {
    *line.mutable_item() = *linked;
  }
  if (input.mark()) {
    protocol::Mark* mark = line.mutable_mark();
    mark->set_land(static_cast<uint32_t>(player.land));
    mark->set_x(player.x.metres());
    mark->set_z(player.z.metres());
  }
  return line;
}

void ChatService::Say(uint32_t id, const protocol::Input& input) {
  std::optional<protocol::Chat> line =
      Compose(id, input.say(), input, protocol::CHANNEL_WORLD);
  if (!line) {
    return;
  }
  metrics_.AddChatLine("said");
  line->set_at(UnixMs() / 1000);
  LOG(INFO) << line->name() << ": " << line->text();
  if (log_ != nullptr) {
    if (const absl::Status kept = log_->Keep(world_, *line); !kept.ok()) {
      LOG(ERROR) << "couldn't keep a line of chat: " << kept;
    }
  }
  *lines_.add_chat() = *std::move(line);
}

void ChatService::GuildSay(uint32_t id, const protocol::Input& input) {
  const Membership* member = guilds_.Of(id);
  if (member == nullptr) {
    clients_.Refuse(id, Msg("You're in no guild."));
    return;
  }
  std::optional<protocol::Chat> line =
      Compose(id, input.guild().say(), input, protocol::CHANNEL_GUILD);
  if (!line) {
    return;
  }
  metrics_.AddChatLine("said");
  line->set_at(UnixMs() / 1000);
  LOG(INFO) << "[" << member->name << "] " << line->name() << ": "
            << line->text();
  if (log_ != nullptr) {
    if (const absl::Status kept = log_->Keep(world_, *line, member->guild);
        !kept.ok()) {
      LOG(ERROR) << "couldn't keep a line of guild chat: " << kept;
    }
  }
  protocol::World said;
  *said.add_chat() = *std::move(line);
  guilds_.Send(member->guild, said);
}

void ChatService::Whisper(uint32_t id, const protocol::Input& input) {
  std::optional<protocol::Chat> line =
      Compose(id, input.whisper().text(), input, protocol::CHANNEL_WHISPER);
  if (!line) {
    return;
  }
  const uint32_t heard = copies_.PlayerNamed(input.whisper().name());
  if (heard == 0) {
    SendOffline(id, input.whisper().name(), *std::move(line));
    return;
  }
  Deliver(id, heard, *std::move(line));
}

void ChatService::Deliver(uint32_t id, uint32_t heard, protocol::Chat line) {
  metrics_.AddChatLine("whispered");
  const std::string& to = copies_.PlayerOf(heard).name;
  // Log the names but not the text, since whispers are private.
  LOG(INFO) << line.name() << " whispered to " << to;
  protocol::World said;
  *said.add_chat() = std::move(line);
  clients_.Send(heard, said);
  said.mutable_chat(0)->set_to(to);
  clients_.Send(id, said);
}

void ChatService::RefuseUnknown(uint32_t id) {
  metrics_.AddChatLine("refused");
  clients_.Refuse(
      id, Msg("Nobody of that name is playing in $0 now.", Name(world_)),
      protocol::CHANNEL_WHISPER);
}

void ChatService::SendOffline(uint32_t id, const std::string& name,
                              protocol::Chat line) {
  if (log_ == nullptr) {
    RefuseUnknown(id);
    return;
  }
  storage_.Run(
      [world = world_, name](Stores& stores) {
        return stores.players.NameOf(world, name);
      },
      [this, id,
       line = std::move(line)](const absl::StatusOr<std::string>& named) {
        if (!named.ok()) {
          RefuseUnknown(id);
          return;
        }
        // They may have logged in during the read.
        if (const uint32_t heard = copies_.PlayerNamed(*named); heard != 0) {
          Deliver(id, heard, line);
          return;
        }
        KeepWhisper(id, *named, line);
      });
}

void ChatService::KeepWhisper(uint32_t id, const std::string& to,
                              protocol::Chat line) {
  line.set_at(UnixMs() / 1000);
  if (const absl::Status waits = log_->Wait(world_, to, line); !waits.ok()) {
    LOG(ERROR) << "couldn't keep a whisper: " << waits;
    clients_.Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  metrics_.AddChatLine("whispered");
  LOG(INFO) << line.name() << " whispered to " << to << ", offline";
  protocol::World said;
  *said.add_chat() = std::move(line);
  said.mutable_chat(0)->set_to(to);
  clients_.Send(id, said);
  clients_.Notify(
      id,
      Msg("$0 is offline, and reads your whisper on logging in, within a "
          "day.",
          Name(to)),
      protocol::CHANNEL_WHISPER);
}

void ChatService::SayNearby(uint32_t id, const protocol::Input& input) {
  std::optional<protocol::Chat> line =
      Compose(id, input.nearby(), input, protocol::CHANNEL_NEARBY);
  if (!line) {
    return;
  }
  metrics_.AddChatLine("nearby");
  LOG(INFO) << "(nearby) " << line->name() << ": " << line->text();
  protocol::World said;
  *said.add_chat() = *std::move(line);
  SendNearby(id, said);
}

void ChatService::Emote(uint32_t id, uint32_t emote) {
  if (!clients_.Allow(id, Limit::kChat)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> struck = copies_.WorldOf(id)->Emote(id, emote);
  if (!struck.ok()) {
    clients_.Refuse(id, SentenceOf(struck.status()));
    return;
  }
  protocol::World told;
  protocol::Chat* line = told.add_chat();
  *line->mutable_message() = struck->message;
  line->set_channel(protocol::CHANNEL_NEARBY);
  LOG(INFO) << "(nearby) " << struck->english;
  SendNearby(id, told);
}

void ChatService::Roll(uint32_t id, uint32_t most) {
  if (Muted(id)) {
    return;
  }
  if (!clients_.Allow(id, Limit::kChat)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> rolled = copies_.WorldOf(id)->Roll(id, most);
  if (!rolled.ok()) {
    clients_.Refuse(id, SentenceOf(rolled.status()));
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

void ChatService::SendNearby(uint32_t id, const protocol::World& told) {
  const World& land = *copies_.WorldOf(id);
  const Player& from = land.players().at(id);
  const auto bytes =
      std::make_shared<const std::string>(told.SerializeAsString());
  const Cell cell = CellOf(from.x, from.z);
  for (const auto& [other, player] : land.players()) {
    if (Near(CellOf(player.x, player.z), cell)) {
      clients_.Send(other, bytes);
    }
  }
}

std::optional<items::Stack> ChatService::Linked(uint32_t id,
                                                const items::Stack& link) {
  if (link.item() == 0) {
    return items::Stack();
  }
  const protocol::Inventory& held = copies_.PlayerOf(id).inventory.items();
  for (const auto* slots : {&held.bag(), &held.worn()}) {
    for (const auto& [slot, stack] : *slots) {
      if (stack.item() == link.item() && stack.serial() == link.serial()) {
        items::Stack shown = stack;
        shown.clear_count();
        return shown;
      }
    }
  }
  clients_.Refuse(id, Msg("You don't have that item, so nobody heard that."));
  return std::nullopt;
}

void ChatService::Mute(uint32_t id, std::chrono::minutes time) {
  mutes_[id] = std::chrono::steady_clock::now() + time;
}

bool ChatService::Muted(uint32_t id) {
  const auto mute = mutes_.find(id);
  const auto now = std::chrono::steady_clock::now();
  if (mute == mutes_.end() || mute->second <= now) {
    return false;
  }
  const auto minutes =
      std::chrono::ceil<std::chrono::minutes>(mute->second - now).count();
  metrics_.AddChatLine("refused");
  clients_.Refuse(id,
                  MsgN("You're muted for $0 more minute.",
                       "You're muted for $0 more minutes.", minutes, minutes));
  return true;
}

void ChatService::SendEarlier(uint32_t id) {
  if (log_ == nullptr) {
    return;
  }
  absl::StatusOr<std::vector<protocol::Chat>> earlier = log_->Earlier(world_);
  if (const Membership* member = guilds_.Of(id);
      earlier.ok() && member != nullptr) {
    absl::StatusOr<std::vector<protocol::Chat>> guild =
        log_->Earlier(world_, member->guild);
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
  const std::string& name = copies_.PlayerOf(id).name;
  const absl::StatusOr<std::vector<protocol::Chat>> waiting =
      log_->TakeWaiting(world_, name);
  if (waiting.ok()) {
    for (const protocol::Chat& line : *waiting) {
      *told.add_chat() = line;
    }
  } else {
    LOG(ERROR) << "couldn't read the whispers waiting for player " << id << ": "
               << waiting.status();
  }
  if (told.chat_size() > 0) {
    clients_.Send(id, told);
  }
}

void ChatService::SendLines() {
  ZoneScoped;
  if (lines_.chat().empty()) {
    return;
  }
  const auto bytes =
      std::make_shared<const std::string>(lines_.SerializeAsString());
  for (const uint32_t id : clients_.Ids()) {
    clients_.Send(id, bytes);
  }
  lines_.Clear();
}

}  // namespace nanommo
