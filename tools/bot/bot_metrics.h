#ifndef NANOMMO_TOOLS_BOT_BOT_METRICS_H_
#define NANOMMO_TOOLS_BOT_BOT_METRICS_H_

#include <chrono>
#include <memory>
#include <string>

#include "prometheus/family.h"
#include "prometheus/gauge.h"
#include "prometheus/histogram.h"
#include "prometheus/registry.h"

namespace nanommo {

class BotMetrics {
 public:
  explicit BotMetrics(const std::string& transport);

  void ObserveAge(std::chrono::microseconds age);

  void SetConnected(int bots);

  /// `result` is ok, refused, failed or timeout.
  void ObserveLogin(const char* result, std::chrono::nanoseconds time);

  const std::shared_ptr<prometheus::Registry>& registry() const {
    return registry_;
  }

 private:
  std::shared_ptr<prometheus::Registry> registry_;
  prometheus::Histogram& age_seconds_;
  prometheus::Gauge& connected_;
  prometheus::Family<prometheus::Histogram>& logins_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BOT_METRICS_H_
