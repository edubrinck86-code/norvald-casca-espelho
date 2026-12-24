#pragma once

// Um segredo na área de transferência: entra marcado como senha (a casca não guarda no histórico) e sai em 30 s.

#include "core/timer_manager.h"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace norvald {

  struct CofreCopiaGanchos {
    std::function<bool(std::string)> copiar;
    std::function<std::optional<std::string>()> textoCopiado;
    std::function<void()> limparCopia;
  };

  class CofreCopia {
  public:
    void ligar(CofreCopiaGanchos ganchos) { m_ganchos = std::move(ganchos); }
    [[nodiscard]] bool disponivel() const { return static_cast<bool>(m_ganchos.copiar); }
    [[nodiscard]] bool copiar(std::string_view segredo);

  private:
    void conferir();

    CofreCopiaGanchos m_ganchos;
    Timer m_limpa;
    std::array<unsigned char, 32> m_resumo{};
  };

} // namespace norvald
