#ifndef NANOMMO_TOOLS_BOT_TOWN_COMMANDS_H_
#define NANOMMO_TOOLS_BOT_TOWN_COMMANDS_H_

#include <chrono>
#include <deque>
#include <sstream>
#include <string>
#include <utility>

namespace nanommo {

// The town reads commands faster than it discovers and logs in new players.
// Keep their lines in order without holding up the rest of the town.
class TownCommands {
 public:
  using Clock = std::chrono::steady_clock;

  void Add(const std::string& line, Clock::time_point now) {
    std::istringstream words(line);
    Command next;
    if (!(words >> next.who >> next.action)) {
      return;
    }
    words >> next.word;
    next.expires = now + std::chrono::minutes(2);
    pending_.push_back(std::move(next));
  }

  struct Command {
    std::string who;
    std::string action;
    std::string word;
    Clock::time_point expires;

    bool global() const {
      return action == "weather" || action == "time" || action == "wind";
    }
  };

  template <typename Ready, typename Send, typename Expired>
  void Drain(Clock::time_point now, Ready ready, Send send, Expired expired) {
    std::deque<Command> waiting;
    for (Command& next : pending_) {
      if (now >= next.expires) {
        expired(next);
      } else if (ready(next)) {
        send(next);
      } else {
        waiting.push_back(std::move(next));
      }
    }
    pending_.swap(waiting);
  }

 private:
  std::deque<Command> pending_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_TOWN_COMMANDS_H_
