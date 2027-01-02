#ifndef NANOMMO_TOOLS_BOT_ATTENDANCE_H_
#define NANOMMO_TOOLS_BOT_ATTENDANCE_H_

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace nanommo {

/// Which characters of a town are in, by the names in the files, which change
/// while the bots run.
class Attendance {
 public:
  /// The names of the files as they are now.
  void Read(const std::vector<std::string>& names);

  bool In(std::string_view name) const;

  /// Characters that are in.
  int count() const;

 private:
  /// A name has to be missing this many times in a row, since a file can be
  /// read while it's half written.
  static constexpr int kGone = 2;

  /// Reads in a row without the name.
  std::map<std::string, int, std::less<>> missing_;
};

/// Share of the bots that follow, so that no more than `most` of `in` do. 0 is
/// for as many as the share gives.
float FollowShareOf(float share, int most, int in);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_ATTENDANCE_H_
