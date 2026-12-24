#include "server/telemetry/logging.h"

#include <cstdio>
#include <string>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include "server/telemetry/tracing.h"

namespace {
using ::testing::AllOf;
using ::testing::EndsWith;
using ::testing::HasSubstr;
using ::testing::IsEmpty;
using ::testing::Not;
using ::testing::StartsWith;

class LogWriterTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_NE(out_, nullptr);
    ASSERT_NE(errors_, nullptr);
  }
  void TearDown() override {
    std::fclose(out_);
    std::fclose(errors_);
  }

  static std::string Read(std::FILE* file) {
    std::string text(4096, '\0');
    std::rewind(file);
    text.resize(std::fread(text.data(), 1, text.size(), file));
    return text;
  }

  std::FILE* out_ = std::tmpfile();
  std::FILE* errors_ = std::tmpfile();
  nanommo::LogWriter writer_{out_, errors_};
};

}  // namespace

TEST_F(LogWriterTest, WritesInfoToOut) {
  LOG(INFO).ToSinkOnly(&writer_) << "bob joined";
  EXPECT_THAT(Read(out_), AllOf(StartsWith("I"), HasSubstr("logging_test.cc:"),
                                EndsWith("] bob joined\n")));
  EXPECT_THAT(Read(errors_), IsEmpty());
}

TEST_F(LogWriterTest, WritesWarningsToOut) {
  LOG(WARNING).ToSinkOnly(&writer_) << "60ms behind";
  EXPECT_THAT(Read(out_), AllOf(StartsWith("W"), EndsWith("] 60ms behind\n")));
  EXPECT_THAT(Read(errors_), IsEmpty());
}

TEST_F(LogWriterTest, WritesErrorsToErrors) {
  LOG(ERROR).ToSinkOnly(&writer_) << "no Redis";
  EXPECT_THAT(Read(errors_), AllOf(StartsWith("E"), EndsWith("] no Redis\n")));
  EXPECT_THAT(Read(out_), IsEmpty());
}

TEST_F(LogWriterTest, KeepsAnEntryOnOneLine) {
  LOG(ERROR).ToSinkOnly(&writer_) << "ClickHouse answered 500:\nno table\n";
  EXPECT_THAT(Read(errors_), EndsWith("] ClickHouse answered 500: no table\n"));
}

TEST_F(LogWriterTest, KeepsAStatusOnOneLine) {
  LOG(ERROR).ToSinkOnly(&writer_) << absl::UnavailableError("no Redis");
  const std::string line = Read(errors_);
  EXPECT_THAT(line, HasSubstr("] UNAVAILABLE: no Redis"));
  EXPECT_EQ(line.find('\n'), line.size() - 1);
}

TEST_F(LogWriterTest, EndsALineInATraceWithItsId) {
  nanommo::StartTracing("test",
                        [](const std::string&) { return absl::OkStatus(); });
  std::string id;
  {
    const nanommo::Span span =
        nanommo::StartSpan("hello", nanommo::SpanKind::kServer);
    id = span.context().trace_id();
    LOG(INFO).ToSinkOnly(&writer_) << "bob joined";
  }
  nanommo::StopTracing();
  EXPECT_THAT(Read(out_), EndsWith("] bob joined trace_id=" + id + "\n"));
}

TEST(StartLoggingDeathTest, KeepsErrorsAndFatalsOnStderrOnce) {
  EXPECT_DEATH(
      {
        nanommo::StartLogging();
        LOG(INFO) << "quiet";
        LOG(ERROR) << "loud";
        LOG(FATAL) << "last";
      },
      AllOf(HasSubstr("] loud\n"), HasSubstr("] last\n"),
            Not(HasSubstr("quiet")),
            Not(HasSubstr("before absl::InitializeLog"))));
}
