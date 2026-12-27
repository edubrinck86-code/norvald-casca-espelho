#pragma once

// Norvald: liga a máquina da espiada à casca. É o único dono do estado: a hora da barra e o painel só contam o que
// aconteceu; este objeto arma o timer do `prazo()` e abre ou fecha o painel.

#include "core/timer_manager.h"
#include "shell/norvald/espiada_maquina.h"

class InputArea;
struct wl_output;

namespace norvald::espiada {

  inline constexpr const char* kPainel = "espiada";

  class Controle {
  public:
    static Controle& instancia();

    // a peça da barra que chama a espiada
    void escutar(InputArea& area, wl_output* saida);
    void painelEntrou();
    void painelSaiu();
    void painelFechou();

    [[nodiscard]] wl_output* saida() const noexcept { return m_saida; }

  private:
    Controle() = default;
    [[nodiscard]] static std::int64_t agoraMs();
    void rearmar();
    void disparar();

    Maquina m_maquina;
    Timer m_timer;
    wl_output* m_saida = nullptr;
  };

} // namespace norvald::espiada
