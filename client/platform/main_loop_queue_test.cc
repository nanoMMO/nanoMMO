#include "client/platform/main_loop_queue.h"

#include <chrono>
#include <future>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {
void RunUntilBack(MainLoopQueue& queue) {
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (queue.out() > 0 && std::chrono::steady_clock::now() < deadline) {
    queue.Run();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}

TEST(MainLoopQueue, RunsWorkFromOtherThreadsOnItsOwnInTheOrderPosted) {
  MainLoopQueue queue;
  const std::thread::id main = std::this_thread::get_id();
  std::vector<std::pair<int, int>> ran;
  std::vector<std::thread::id> ran_on;
  std::vector<std::thread> posters;
  for (int poster = 0; poster < 2; ++poster) {
    posters.emplace_back([&queue, &ran, &ran_on, poster] {
      for (int i = 0; i < 100; ++i) {
        queue.Post([&ran, &ran_on, poster, i] {
          ran.emplace_back(poster, i);
          ran_on.push_back(std::this_thread::get_id());
        });
      }
    });
  }
  for (std::thread& poster : posters) {
    poster.join();
  }
  EXPECT_TRUE(ran.empty());

  queue.Run();
  ASSERT_EQ(ran.size(), 200u);
  for (const std::thread::id on : ran_on) {
    EXPECT_EQ(on, main);
  }
  std::vector<int> next(2, 0);
  for (const auto& [poster, i] : ran) {
    EXPECT_EQ(i, next[poster]) << "poster " << poster;
    next[poster] = i + 1;
  }

  queue.Run();
  EXPECT_EQ(ran.size(), 200u);
}

TEST(MainLoopQueue, HandsACallsResultBackToTheMainLoopAndCountsItOutUntilThen) {
  MainLoopQueue queue;
  const std::thread::id main = std::this_thread::get_id();
  std::promise<void> answer;
  std::shared_future<void> answered = answer.get_future().share();
  std::thread::id slow_on;
  std::vector<std::string> done;
  std::vector<std::thread::id> done_on;
  const auto keep = [&](std::string result) {
    done.push_back(std::move(result));
    done_on.push_back(std::this_thread::get_id());
  };

  queue.Start(
      [&slow_on, answered] {
        slow_on = std::this_thread::get_id();
        answered.wait();
        return std::string("slow");
      },
      keep);
  queue.Start([] { return std::string("quick"); }, keep);
  EXPECT_EQ(queue.out(), 2);

  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (done.empty() && std::chrono::steady_clock::now() < deadline) {
    queue.Run();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  EXPECT_EQ(done, std::vector<std::string>{"quick"});
  EXPECT_EQ(queue.out(), 1);

  answer.set_value();
  RunUntilBack(queue);
  EXPECT_EQ(queue.out(), 0);
  EXPECT_EQ(done, (std::vector<std::string>{"quick", "slow"}));
  for (const std::thread::id on : done_on) {
    EXPECT_EQ(on, main);
  }
  EXPECT_NE(slow_on, main);
}

TEST(MainLoopQueue, WaitsForACallStillOutAsItGoes) {
  bool returned = false;
  bool done = false;
  {
    MainLoopQueue queue;
    queue.Start(
        [&returned] {
          std::this_thread::sleep_for(std::chrono::milliseconds(20));
          returned = true;
          return 0;
        },
        [&done](int) { done = true; });
  }
  EXPECT_TRUE(returned);
  EXPECT_FALSE(done);
}

}  // namespace
}  // namespace nanommo
