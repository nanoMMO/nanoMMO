#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "client/app/app.h"
#include "client/platform/args.h"
#include "client/platform/files.h"
#include "client/platform/window.h"
#include "common/content/content.h"
#include "common/content/pack.h"
#include "common/content/seal.h"
#include "common/protocol/version.h"

#ifdef __ANDROID__
#include "client/ports/android/log.h"
#endif

namespace {

constexpr nanommo::ContentKey kContentKey =
    nanommo::KeyFromHex(NANOMMO_CONTENT_KEY).value();

constexpr bool kPackedContent = NANOMMO_PACK_CONTENT;

}  // namespace

int main(int argc, char* argv[]) {
#ifdef __ANDROID__
  // An app's standard output goes nowhere, so its lines go to Android's log.
  nanommo::LogToLogcat();
#endif
  std::cout << "nanommo client: version " << nanommo::kVersion << '\n';
  const nanommo::Args args = nanommo::StartedWith(argc, argv);

  std::optional<std::string> pack = args.pack;
  if (kPackedContent && !pack && !args.watch) {
    pack = nanommo::AppFolder() + "content.pack";
  }
  absl::StatusOr<nanommo::Content> content =
      pack
          ? nanommo::ReadPack(*pack, kContentKey)
          : nanommo::ReadContent(args.watch.value_or(nanommo::ContentFolder()));
  if (!content.ok()) {
    std::cerr << "nanommo client: " << content.status() << "\n";
    return 1;
  }
  const uint64_t content_hash = nanommo::ClientHash(*content);
  std::cout << "nanommo client: content "
            << absl::StrCat(absl::Hex(content_hash, absl::kZeroPad16)) << '\n';

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("nanoMMO", 1280, 720);
  if (!window.ok()) {
    std::cerr << "nanommo client: " << window.status() << "\n";
    return 1;
  }
  nanommo::App app(args, *std::move(content), content_hash, **window);
  while (!(*window)->ShouldClose()) {
    app.Frame();
  }
  return 0;
}
