#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"

#include "common/content/content.h"
#include "common/content/pack.h"
#include "common/content/seal.h"
#include "common/content/text.h"

namespace {

[[noreturn]] void Fail(std::string_view message) {
  std::cerr << "nanommo_pack: " << message << '\n';
  std::exit(1);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 4) {
    std::cerr << "usage: nanommo_pack <content folder> <key file> <pack>\n";
    return 1;
  }
  const absl::StatusOr<std::string> hex = nanommo::ReadFile(argv[2]);
  if (!hex.ok()) {
    Fail(hex.status().message());
  }
  const std::optional<nanommo::ContentKey> key =
      nanommo::KeyFromHex(absl::StripAsciiWhitespace(*hex));
  if (!key) {
    Fail(absl::StrCat(argv[2], " doesn't hold a key of 64 hex digits"));
  }
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(argv[1]);
  if (!content.ok()) {
    Fail(content.status().message());
  }
  const absl::StatusOr<std::string> pack = nanommo::PackContent(*content, *key);
  if (!pack.ok()) {
    Fail(pack.status().message());
  }
  std::ofstream file(argv[3], std::ios::binary);
  file << *pack;
  file.close();
  if (!file) {
    Fail(absl::StrCat("couldn't write ", argv[3]));
  }
  const absl::StatusOr<nanommo::Content> packed =
      nanommo::ReadPack(argv[3], *key);
  if (!packed.ok()) {
    Fail(packed.status().message());
  }
  const uint64_t hash = nanommo::ClientHash(*packed);
  if (hash != nanommo::ClientHash(*content)) {
    Fail(absl::StrCat(argv[3], " hashes differently from ", argv[1]));
  }
  std::cout << "nanommo_pack: content "
            << absl::StrCat(absl::Hex(hash, absl::kZeroPad16)) << " in "
            << argv[3] << ", " << pack->size() << " bytes\n";
  return 0;
}
