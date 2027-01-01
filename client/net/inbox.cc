#include "client/net/inbox.h"

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <deque>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

constexpr std::size_t kChatLines = 100;

// Seconds.
constexpr int64_t kRepeats = 10;

}  // namespace

bool RepeatsRefusal(const std::deque<protocol::Chat>& lines,
                    const protocol::Chat& line) {
  if (!line.refused()) {
    return false;
  }
  protocol::Chat same = line;
  for (const protocol::Chat& earlier : std::views::reverse(lines)) {
    if (!earlier.refused() || earlier.at() + kRepeats < line.at()) {
      return false;
    }
    same.set_at(earlier.at());
    if (same.SerializeAsString() == earlier.SerializeAsString()) {
      return true;
    }
  }
  return false;
}

absl::Status Inbox::Take(std::string_view message) {
  protocol::World world;
  if (!world.ParseFromArray(message.data(), static_cast<int>(message.size()))) {
    return absl::DataLossError("couldn't read the server's message");
  }
  // Each of these is sent as a separate World message, without a snapshot.
  if (world.has_move()) {
    move_ = world.move();
  } else if (world.has_inventory()) {
    inventory_ = world.inventory();
  } else if (world.has_quests()) {
    quests_ = world.quests();
  } else if (world.has_guild()) {
    guild_ = world.guild();
  } else if (world.has_trade()) {
    trade_ = world.trade();
  } else if (world.has_duel()) {
    duel_ = world.duel();
  } else if (world.has_party()) {
    party_ = world.party();
  } else if (world.has_friends()) {
    friends_ = world.friends();
  } else if (world.has_drops()) {
    drops_.Take(world.drops(), SeenDrops::Clock::now());
  } else if (world.has_harvests()) {
    harvests_.Take(world.harvests());
  } else if (world.has_invite()) {
    invite_ = world.invite();
  } else if (!world.events().empty()) {
    events_.insert(events_.end(), world.events().begin(), world.events().end());
  } else if (world.chat().empty()) {
    Add(world);
  } else {
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    for (protocol::Chat line : world.chat()) {
      if (line.at() == 0) {
        line.set_at(now);
      }
      if (!RepeatsRefusal(chat_, line)) {
        chat_.push_back(std::move(line));
      }
    }
    while (chat_.size() > kChatLines) {
      chat_.pop_front();
    }
  }
  return absl::OkStatus();
}

void Inbox::KeepChat(const std::deque<protocol::Chat>& earlier) {
  chat_.insert(chat_.begin(), earlier.begin(), earlier.end());
  while (chat_.size() > kChatLines) {
    chat_.pop_front();
  }
}

void Inbox::Add(const protocol::World& part) {
  parts_.Add(part);
  world_ = parts_.world();
}

std::vector<protocol::Event> Inbox::TakeEvents() {
  return std::exchange(events_, {});
}

std::optional<protocol::GuildInvite> Inbox::TakeInvite() {
  return std::exchange(invite_, std::nullopt);
}

}  // namespace nanommo
