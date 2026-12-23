#include "client/platform/window.h"

#include <cstdarg>
#include <cstdio>
#include <string>

#include <raylib.h>
#include <rlgl.h>
#include "gtest/gtest.h"

namespace {

std::string& Said() {
  static std::string said;
  return said;
}

void Listen(int /*level*/, const char* format, va_list arguments) {
  char line[256];
  std::vsnprintf(line, sizeof(line), format, arguments);
  Said() += line;
}

TEST(Window, OpensWithoutOpenGlErrors) {
  const auto window = nanommo::Window::Create(
      "test", 64, 64, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  SetTraceLogCallback(Listen);
  rlCheckErrors();
  SetTraceLogCallback(nullptr);
  EXPECT_EQ(Said(), "");
}

}  // namespace
