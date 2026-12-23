#ifndef NANOMMO_CLIENT_UI_ICON_H_
#define NANOMMO_CLIENT_UI_ICON_H_

#include <cstdint>
#include <string>

namespace nanommo {

/// Encodes a Font Awesome code point, U+E000 to U+F8FF, as UTF-8.
inline std::string Icon(uint32_t code) {
  return {static_cast<char>(0xE0 | (code >> 12)),
          static_cast<char>(0x80 | ((code >> 6) & 0x3F)),
          static_cast<char>(0x80 | (code & 0x3F))};
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_ICON_H_
