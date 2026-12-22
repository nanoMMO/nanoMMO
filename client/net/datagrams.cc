#include "client/net/datagrams.h"

#include <system_error>

#include "asio/buffer.hpp"

namespace nanommo {

std::size_t TakeDatagrams(asio::ip::udp::socket& socket, std::span<char> room,
                          const std::function<void(std::string_view)>& take) {
  std::size_t taken = 0;
  for (;;) {
    std::error_code error;
    const std::size_t size =
        socket.receive(asio::buffer(room.data(), room.size()), 0, error);
    if (error) {
      return taken;
    }
    take({room.data(), size});
    ++taken;
  }
}

}  // namespace nanommo
