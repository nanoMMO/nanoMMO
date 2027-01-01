#ifndef NANOMMO_CLIENT_FIGURES_LAZY_CHARACTERS_H_
#define NANOMMO_CLIENT_FIGURES_LAZY_CHARACTERS_H_

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "client/figures/characters.h"

namespace nanommo {

/// Characters by id, each built when it's first asked for.
class LazyCharacters {
 public:
  using Build = std::function<std::unique_ptr<Characters>()>;

  void Add(uint32_t id, Build build);

  void clear() { looks_.clear(); }

  bool contains(uint32_t id) const { return looks_.contains(id); }

  /// Builds those of them that nobody has asked for yet.
  void BuildAll(const std::set<uint32_t>& ids) const;

  /// Null for an unknown id, and for a body that can't be built.
  const Characters* Find(uint32_t id) const;

 private:
  struct Looks {
    /// Empty once it has run.
    Build build;
    std::unique_ptr<Characters> built;
  };

  mutable std::map<uint32_t, Looks> looks_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_LAZY_CHARACTERS_H_
