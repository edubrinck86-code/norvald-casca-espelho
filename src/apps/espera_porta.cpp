#include "apps/espera_porta.h"

#include <utility>

namespace norvald::apps {

  void EsperaPorta::juntar(std::function<void()> pedido) {
    if (m_pedidos.empty()) {
      m_prazo.start(kPrazo, [this] { soltar(); }); // sem rede: responde o que houver, e a resposta diz a falha
    }
    m_pedidos.push_back(std::move(pedido));
  }

  void EsperaPorta::soltar() {
    m_prazo.stop();
    for (auto& p : std::exchange(m_pedidos, {})) {
      p();
    }
  }

} // namespace norvald::apps
