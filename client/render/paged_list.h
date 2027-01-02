#ifndef NANOMMO_CLIENT_RENDER_PAGED_LIST_H_
#define NANOMMO_CLIENT_RENDER_PAGED_LIST_H_

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace nanommo {

/// A list that grows a page at a time. A std::vector doubles as it grows, and
/// has its old and its new elements in memory at once as it moves them.
template <typename T>
class PagedList {
 public:
  static constexpr std::size_t kEach =
      std::max<std::size_t>(16 * 1024 / sizeof(T), 1);

  void Add(T value) {
    if (size_ % kEach == 0) {
      pages_.emplace_back();
      // The first one grows as it's needed, for the many short lists.
      if (size_ > 0) {
        pages_.back().reserve(kEach);
      }
    }
    pages_.back().push_back(std::move(value));
    ++size_;
  }

  std::size_t size() const { return size_; }

  const T& operator[](std::size_t i) const {
    return pages_[i / kEach][i % kEach];
  }

  T& operator[](std::size_t i) { return pages_[i / kEach][i % kEach]; }

  /// Calls visit(value) for each in order.
  template <typename Visit>
  void Each(const Visit& visit) const {
    for (const std::vector<T>& page : pages_) {
      for (const T& value : page) {
        visit(value);
      }
    }
  }

 private:
  std::vector<std::vector<T>> pages_;
  std::size_t size_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PAGED_LIST_H_
