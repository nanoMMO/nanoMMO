#ifndef NANOMMO_COMMON_CONTENT_PACK_H_
#define NANOMMO_COMMON_CONTENT_PACK_H_

#include <string>

#include "absl/status/statusor.h"

#include "common/content/content.h"
#include "common/content/seal.h"

namespace nanommo {

/// The content as a sealed `pack::Pack`, which a release client reads.
absl::StatusOr<std::string> PackContent(const Content& content,
                                        const ContentKey& key);

/// Reads a sealed pack, and calls UseWorld as ReadContent does.
absl::StatusOr<Content> ReadPack(const std::string& path,
                                 const ContentKey& key);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_PACK_H_
