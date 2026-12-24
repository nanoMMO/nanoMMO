#include "server/net/clients.h"

#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"

#include "common/protocol/framing.h"

namespace nanommo {

namespace {

TokenBucket BucketFor(Limit limit) {
  switch (limit) {
    case Limit::kChat:
      return {5, std::chrono::seconds(2)};
    case Limit::kStory:
      // A story takes up to 100 tokens of inference.
      return {1, std::chrono::seconds(10)};
    case Limit::kItem:
      return {10, std::chrono::milliseconds(100)};
    // A MySQL transaction per guild action, on the storage thread.
    case Limit::kGuild:
    case Limit::kDuel:
    case Limit::kCraft:
      return {3, std::chrono::seconds(1)};
    case Limit::kReport:
      // A MySQL INSERT per report, on the storage thread.
      return {3, std::chrono::minutes(1)};
  }
  return {1, std::chrono::seconds(1)};
}

}  // namespace

void Clients::Add(uint32_t id, std::shared_ptr<Session> session) {
  clients_[id] = {.session = std::move(session), .limits = {}};
}

void Clients::Remove(uint32_t id) { clients_.erase(id); }

std::vector<uint32_t> Clients::Ids() const {
  std::vector<uint32_t> ids;
  ids.reserve(clients_.size());
  for (const auto& [id, client] : clients_) {
    ids.push_back(id);
  }
  return ids;
}

bool Clients::Allow(uint32_t id, Limit limit) {
  const auto client = clients_.find(id);
  if (client == clients_.end()) {
    return false;
  }
  return client->second.limits.try_emplace(limit, BucketFor(limit))
      .first->second.Take(std::chrono::steady_clock::now());
}

void Clients::Send(uint32_t id, const protocol::World& message) {
  const auto client = clients_.find(id);
  if (client == clients_.end()) {
    return;
  }
  std::string frame = Frame(message);
  metrics_.AddBytesSent(frame.size());
  client->second.session->Send(std::move(frame));
}

void Clients::Send(uint32_t id, std::shared_ptr<const std::string> shared,
                   std::string own) {
  const auto client = clients_.find(id);
  if (client == clients_.end()) {
    return;
  }
  metrics_.AddBytesSent(kHeaderSize + shared->size() + own.size());
  client->second.session->Send(std::move(shared), std::move(own));
}

void Clients::Close(uint32_t id) {
  if (const auto client = clients_.find(id); client != clients_.end()) {
    // A copy, since closing can call Remove.
    const std::shared_ptr<Session> session = client->second.session;
    session->Close();
  }
}

void Clients::Notify(uint32_t id, const Sentence& said,
                     protocol::Channel channel) {
  Notify(id, said.message, channel);
}

void Clients::Notify(uint32_t id, const protocol::Message& message,
                     protocol::Channel channel, bool refused) {
  protocol::World notice;
  protocol::Chat* line = notice.add_chat();
  *line->mutable_message() = message;
  line->set_channel(channel);
  line->set_refused(refused);
  Send(id, notice);
}

void Clients::Refuse(uint32_t id, const absl::Status& why) {
  if (absl::IsUnavailable(why) || absl::IsInternal(why) ||
      absl::IsAborted(why)) {
    LOG(ERROR) << "an action of player " << id << " failed: " << why;
    Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  Refuse(id, SentenceOf(why));
}

void Clients::Refuse(uint32_t id, const Sentence& why,
                     protocol::Channel channel) {
  Notify(id, why.message, channel, true);
}

}  // namespace nanommo
