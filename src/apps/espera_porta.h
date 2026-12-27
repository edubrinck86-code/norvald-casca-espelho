#pragma once

#include "core/timer_manager.h"

#include <chrono>
#include <functional>
#include <list>
#include <string>

namespace norvald::apps {

  // Pedidos que chegaram antes de o Google responder: esperam a leitura, com prazo, e saem todos juntos.
  class EsperaPorta {
  public:
    static constexpr std::chrono::milliseconds kPrazo{10000};

    void juntar(std::function<void()> pedido);
    void soltar();
    [[nodiscard]] bool vazia() const noexcept { return m_pedidos.empty(); }

  private:
    std::list<std::function<void()>> m_pedidos;
    Timer m_prazo;
  };

} // namespace norvald::apps
