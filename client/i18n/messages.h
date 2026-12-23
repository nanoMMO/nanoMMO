#ifndef NANOMMO_CLIENT_I18N_MESSAGES_H_
#define NANOMMO_CLIENT_I18N_MESSAGES_H_

#include <string>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Translates a server message and fills in its arguments.
/// Player names stay as is.
std::string Translated(const protocol::Message& message,
                       const Content& content);

/// For the login server, whose messages have no content ids.
std::string Translated(const protocol::Message& message);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_MESSAGES_H_
