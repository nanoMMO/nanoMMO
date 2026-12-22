#include "server/net/remembered.h"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "absl/container/flat_hash_map.h"

namespace nanommo {

void Remembered::Start(int64_t sent, uint32_t copy, int64_t seen, bool full,
                       std::size_t size) {
  if (!worlds_.empty() && sent <= worlds_.back().first) {
    worlds_.clear();
    pieces_.clear();
  }
  // Ids are a copy's own, and don't carry on into another.
  before_ = !worlds_.empty() && worlds_.back().second == copy
                ? worlds_.back().first
                : 0;
  if (before_ == 0) {
    pieces_.clear();
  } else {
    absl::erase_if(pieces_, [this](const auto& entry) {
      return entry.second.last != before_;
    });
  }
  has_ = 0;
  for (const auto& [when, in] : worlds_) {
    if (when == seen && in == copy) {
      has_ = when;
    }
  }
  sent_ = sent;
  if (full) {
    named_from_ = sent;
  }
  worlds_.emplace_back(sent, copy);
  while (worlds_.size() > kMostWorlds) {
    worlds_.pop_front();
  }
  pieces_.reserve(pieces_.size() + size);
}

Remembered::Piece& Remembered::Note(uint64_t key, std::size_t hash) {
  Piece& piece = pieces_[key];
  if (piece.last != before_ || before_ == 0 || piece.hash != hash ||
      piece.held) {
    piece.hash = hash;
    piece.since = sent_;
    piece.held = false;
  }
  piece.last = sent_;
  return piece;
}

void Remembered::Sent(Piece& piece, bool named) {
  piece.priority = 0.0f;
  if (named) {
    piece.named = sent_;
  }
}

void Remembered::Hold(Piece& piece) {
  if (!Has(piece)) {
    piece.held = true;
  }
}

}  // namespace nanommo
