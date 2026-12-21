#ifndef NANOMMO_CLIENT_I18N_MESSAGES_H_
#define NANOMMO_CLIENT_I18N_MESSAGES_H_

#include <string>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The server's English, translated. Names that players gave stay as they are.
std::string Translated(const protocol::Message& message,
                       const Content& content);

/// From the login server, which names none of the content.
std::string Translated(const protocol::Message& message);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_MESSAGES_H_
