#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace compositors::wayfire {

  // Moldura do IPC do Wayfire: 4 bytes little-endian com o tamanho, depois o JSON. Separada do socket para ser
  // testada sem compositor e porque uma leitura pode trazer meia moldura ou várias de uma vez.
  class WayfireFrameCodec {
  public:
    // Teto de uma moldura. Um tamanho absurdo significa fluxo corrompido; sem teto o buffer cresceria sem fim.
    static constexpr std::size_t kMaxFrameBytes = 16U * 1024U * 1024U;

    [[nodiscard]] static std::string encode(std::string_view json);

    // Acrescenta bytes lidos do socket. Devolve false se o fluxo ficou inválido (tamanho acima do teto).
    [[nodiscard]] bool feed(std::string_view bytes);
    // Próximo JSON completo, ou nullopt se ainda falta chegar.
    [[nodiscard]] std::optional<std::string> next();
    void clear();

  private:
    std::string m_buffer;
    bool m_corrupt = false;
  };

} // namespace compositors::wayfire
