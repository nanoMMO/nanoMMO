#include "server/net/heartbeat.h"

#include <algorithm>
#include <optional>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "asio/post.hpp"

#include "common/protocol/nanommo.pb.h"
#include "server/telemetry/threads.h"

namespace nanommo {

Heartbeat::Heartbeat(asio::io_context& io, const Consul& consul, Server& server,
                     WorldRegistration registration)
    : io_(io),
      consul_(consul),
      server_(server),
      registration_(std::move(registration)),
      timer_(io) {
  asio::post(thread_, [] { NameThisThread("consul"); });
}

void Heartbeat::Stop() {
  timer_.cancel();
  thread_.join();
  if (const absl::Status gone = consul_.Deregister(InstanceId(registration_));
      !gone.ok()) {
    LOG(ERROR) << gone;
  }
}

void Heartbeat::Beat() {
  registration_.players = server_.players();
  registration_.closes = server_.closes();
  registration_.fights = server_.fights();
  if (!reporting_.exchange(true)) {
    asio::post(thread_, [this, now = registration_] {
      Report(now);
      reporting_ = false;
    });
  }
  if (!looking_.exchange(true)) {
    asio::post(thread_, [this] {
      Look();
      looking_ = false;
    });
  }
  timer_.expires_after(kEvery);
  timer_.async_wait([this](std::error_code error) {
    if (!error) {
      Beat();
    }
  });
}

void Heartbeat::Report(const WorldRegistration& now) {
  const std::string instance = InstanceId(now);
  absl::Status status;
  const std::tuple shown{now.players, now.closes, now.fights};
  if (listed_ != shown) {
    status = consul_.Register(now);
  }
  // Registering keeps a critical check critical, and Pass clears it.
  if (status.ok()) {
    status = consul_.Pass(instance);
  }
  if (status.ok()) {
    listed_ = shown;
  } else {
    // Consul loses the services on a restart, so register again.
    listed_.reset();
  }
  // Log changes of state, not each heartbeat.
  const std::string news = status.ToString();
  if (news == said_) {
    return;
  }
  said_ = news;
  if (status.ok()) {
    LOG(INFO) << "registered with Consul as " << instance;
  } else {
    LOG(ERROR) << "couldn't register with Consul: " << status;
  }
}

void Heartbeat::Look() {
  if (!registration_.campus) {
    absl::StatusOr<std::optional<CampusListing>> field =
        consul_.Campus(registration_.name);
    if (field.ok()) {
      asio::post(
          io_, [this, field = *std::move(field)] { server_.SetCampus(field); });
    }
    return;
  }
  const absl::StatusOr<std::vector<protocol::WorldListing>> worlds =
      consul_.Worlds();
  if (!worlds.ok()) {
    return;
  }
  std::optional<protocol::WorldListing> home;
  if (const auto found = std::ranges::find(*worlds, registration_.name,
                                           &protocol::WorldListing::name);
      found != worlds->end()) {
    home = *found;
  }
  asio::post(io_, [this, home] { server_.SetHome(home); });
}

}  // namespace nanommo
