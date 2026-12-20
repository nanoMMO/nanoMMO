#ifndef NANOMMO_COMMON_CONTENT_PACK_H_
#define NANOMMO_COMMON_CONTENT_PACK_H_

#include <string>

#include "absl/status/statusor.h"

#include "common/content/content.h"
#include "common/content/seal.h"

namespace nanommo {

/// The content's files as one `pack::Pack`, with the designed skills, in
/// protobuf's binary format, sealed with the key, which a release client
/// reads in place of the content folder.
absl::StatusOr<std::string> PackContent(const Content& content,
                                        const ContentKey& key);

/// The content sealed in the pack at the path, with its world put in Lands()
/// as ReadContent does, or why not, such as a missing file, another key or a
/// changed byte.
absl::StatusOr<Content> ReadPack(const std::string& path,
                                 const ContentKey& key);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_PACK_H_
