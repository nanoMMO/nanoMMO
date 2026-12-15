#ifndef NANOMMO_CLIENT_I18N_MESSAGES_H_
#define NANOMMO_CLIENT_I18N_MESSAGES_H_

#include <string>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A server sentence in the language in use, its English translated and filled
/// in, with content names translated and names that players gave as they are.
/// In English it's the server's own English.
std::string Translated(const protocol::Message& message,
                       const Content& content);

/// One from the login server, which names nothing of the content's.
std::string Translated(const protocol::Message& message);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_MESSAGES_H_
