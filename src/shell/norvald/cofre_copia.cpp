#include "shell/norvald/cofre_copia.h"

#include "shell/norvald/cofre_tarefa.h"

#include <chrono>
#include <sodium.h>

namespace norvald {
  namespace {

    std::array<unsigned char, 32> resumo(std::string_view s) {
      std::array<unsigned char, 32> h{};
      crypto_generichash(h.data(), h.size(), reinterpret_cast<const unsigned char*>(s.data()), s.size(), nullptr, 0);
      return h;
    }

  } // namespace

  bool CofreCopia::copiar(std::string_view segredo) {
    if (!m_ganchos.copiar || !m_ganchos.copiar(std::string(segredo))) {
      return false;
    }
    m_resumo = resumo(segredo);
    m_limpa.start(std::chrono::seconds(30), [this] { conferir(); });
    return true;
  }

  // só limpa se o que está na área de transferência ainda é o que saiu daqui
  void CofreCopia::conferir() {
    if (!m_ganchos.textoCopiado || !m_ganchos.limparCopia) {
      return;
    }
    auto atual = m_ganchos.textoCopiado();
    if (!atual) {
      return;
    }
    if (resumo(*atual) == m_resumo) {
      m_ganchos.limparCopia();
    }
    zerarTexto(*atual);
  }

} // namespace norvald
