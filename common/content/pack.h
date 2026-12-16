#ifndef NANOMMO_COMMON_CONTENT_PACK_H_
#define NANOMMO_COMMON_CONTENT_PACK_H_

#include <string>

#include "absl/status/statusor.h"
#include "common/content/content.h"
#include "common/content/seal.h"

namespace nanommo {

absl::StatusOr<std::string> PackContent(const Content& content,
                                        const ContentKey& key);

absl::StatusOr<Content> ReadPack(const std::string& path,
                                 const ContentKey& key);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_PACK_H_
