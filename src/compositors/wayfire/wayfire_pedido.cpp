#include "compositors/wayfire/wayfire_pedido.h"

#include "compositors/unix_socket.h"
#include "compositors/wayfire/wayfire_frame_codec.h"

#include <cerrno>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace compositors::wayfire {

  std::optional<nlohmann::json> pedir(const nlohmann::json& mensagem) {
    const char* caminho = std::getenv("WAYFIRE_SOCKET");
    if (caminho == nullptr || caminho[0] == '\0') return std::nullopt;
    const int fd = connectUnixSocket(caminho, 0, kIpcRequestTimeout);
    if (fd < 0) return std::nullopt;

    std::optional<nlohmann::json> resposta;
    if (sendAll(fd, WayfireFrameCodec::encode(mensagem.dump()))) {
      WayfireFrameCodec codec;
      const auto prazo = std::chrono::steady_clock::now() + kIpcRequestTimeout;
      char pedaco[4096];
      while (waitForSocket(fd, POLLIN, prazo)) {
        const ssize_t n = ::recv(fd, pedaco, sizeof(pedaco), 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0 || !codec.feed(std::string_view(pedaco, static_cast<std::size_t>(n)))) break;
        if (auto quadro = codec.next()) {
          auto json = nlohmann::json::parse(*quadro, nullptr, false);
          if (!json.is_discarded()) resposta = std::move(json);
          break;
        }
      }
    }
    ::close(fd);
    return resposta;
  }

} // namespace compositors::wayfire
