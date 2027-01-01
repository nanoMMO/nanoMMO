#include "client/figures/lazy_characters.h"

#include <cstdint>
#include <set>
#include <utility>

namespace nanommo {

void LazyCharacters::Add(uint32_t id, Build build) {
  looks_.insert_or_assign(id, Looks{.build = std::move(build)});
}

void LazyCharacters::BuildAll(const std::set<uint32_t>& ids) const {
  for (const uint32_t id : ids) {
    Find(id);
  }
}

const Characters* LazyCharacters::Find(uint32_t id) const {
  const auto found = looks_.find(id);
  if (found == looks_.end()) {
    return nullptr;
  }
  Looks& looks = found->second;
  if (looks.build) {
    looks.built = std::exchange(looks.build, nullptr)();
  }
  return looks.built.get();
}

}  // namespace nanommo
