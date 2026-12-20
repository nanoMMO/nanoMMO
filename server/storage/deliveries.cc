#include "server/storage/deliveries.h"

#include <cstdint>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "asio/post.hpp"

#include "server/net/threads.h"

namespace nanommo {

Deliveries::Deliveries(asio::io_context& io, Database& database)
    : io_(io), database_(database), thread_(1) {
  asio::post(thread_, [] { NameThisThread("deliveries"); });
}

void Deliveries::Claim(std::set<uint32_t> players, Claimed claimed) {
  asio::post(thread_, [this, players = std::move(players),
                       claimed = std::move(claimed)]() mutable {
    absl::StatusOr<std::vector<Delivery>> taken = Take(players);
    asio::post(io_, [claimed = std::move(claimed),
                     taken = std::move(taken)]() mutable {
      claimed(std::move(taken));
    });
  });
}

void Deliveries::Return(uint32_t id, bool refused) {
  asio::post(thread_, [this, id, refused] {
    const absl::StatusOr<Result> returned = database_.Run(
        refused ? "UPDATE deliveries SET delivered_at = NULL, "
                  "refused_at = CURRENT_TIMESTAMP WHERE id = ?"
                : "UPDATE deliveries SET delivered_at = NULL WHERE id = ?",
        {absl::StrCat(id)});
    if (!returned.ok()) {
      std::cerr << "couldn't return delivery " << id << ": "
                << returned.status() << "\n";
    }
  });
}

absl::StatusOr<std::vector<Delivery>> Deliveries::Take(
    const std::set<uint32_t>& players) {
  const absl::StatusOr<Result> waiting = database_.Run(
      "SELECT id, player, item, count, price FROM deliveries "
      "WHERE delivered_at IS NULL AND refused_at IS NULL");
  if (!waiting.ok()) {
    return waiting.status();
  }
  std::vector<Delivery> taken;
  for (const std::vector<std::string>& row : waiting->rows) {
    Delivery delivery;
    if (!absl::SimpleAtoi(row[0], &delivery.id) ||
        !absl::SimpleAtoi(row[1], &delivery.player) ||
        !absl::SimpleAtoi(row[2], &delivery.item) ||
        !absl::SimpleAtoi(row[3], &delivery.count) ||
        !absl::SimpleAtoi(row[4], &delivery.price) ||
        !players.contains(delivery.player)) {
      continue;
    }
    const absl::StatusOr<Result> claimed = database_.Run(
        "UPDATE deliveries SET delivered_at = CURRENT_TIMESTAMP "
        "WHERE id = ? AND delivered_at IS NULL AND refused_at IS NULL",
        {row[0]});
    if (!claimed.ok()) {
      std::cerr << "couldn't claim delivery " << delivery.id << ": "
                << claimed.status() << "\n";
      break;
    }
    if (claimed->affected_rows == 1) {
      taken.push_back(delivery);
    }
  }
  return taken;
}

}  // namespace nanommo
