#include "shell/dock/dock_espiada_tempos.h"

#include <algorithm>

namespace shell::dock {

  void EspiadaTempos::ponteiroEntrouNoItem(int item, std::int64_t agoraMs) {
    m_itemSobre = item;
    m_prazoFechar.reset();
    if (m_itemAberto == item) {
      m_prazoAbrir.reset(); // voltou ao mesmo ícone: a espiada continua onde está
      return;
    }
    m_prazoAbrir = agoraMs + kIntencaoMs;
  }

  bool EspiadaTempos::cedeParaItemSemJanela(int item) {
    if (m_itemAberto < 0 || m_itemAberto == item) {
      return false;
    }
    clicou();
    return true;
  }

  void EspiadaTempos::ponteiroMoveuNoItem(std::int64_t agoraMs) {
    if (m_itemSobre < 0 || m_itemSobre == m_itemAberto) {
      return;
    }
    m_prazoAbrir = agoraMs + kIntencaoMs;
  }

  void EspiadaTempos::ponteiroSaiuDoItem(std::int64_t agoraMs) {
    m_itemSobre = -1;
    m_prazoAbrir.reset();
    if (m_itemAberto >= 0 && !m_noPainel) {
      m_prazoFechar = agoraMs + kFolgaMs;
    }
  }

  void EspiadaTempos::ponteiroEntrouNoPainel() {
    m_noPainel = true;
    m_prazoFechar.reset();
  }

  void EspiadaTempos::ponteiroSaiuDoPainel(std::int64_t agoraMs) {
    m_noPainel = false;
    if (m_itemAberto >= 0 && m_itemSobre < 0) {
      m_prazoFechar = agoraMs + kFolgaMs;
    }
  }

  void EspiadaTempos::clicou() {
    m_prazoAbrir.reset();
    m_prazoFechar.reset();
    m_itemAberto = -1;
    m_noPainel = false;
  }

  EspiadaTempos::Acao EspiadaTempos::avancar(std::int64_t agoraMs) {
    if (m_prazoFechar.has_value() && agoraMs >= *m_prazoFechar) {
      m_prazoFechar.reset();
      m_itemAberto = -1;
      m_noPainel = false;
      return {.tipo = AcaoTipo::Fechar};
    }
    if (m_prazoAbrir.has_value() && agoraMs >= *m_prazoAbrir && m_itemSobre >= 0) {
      m_prazoAbrir.reset();
      m_itemAberto = m_itemSobre; // troca de app sem fechar antes: quem usa recria o painel
      return {.tipo = AcaoTipo::Abrir, .item = m_itemAberto};
    }
    return {};
  }

  std::optional<std::int64_t> EspiadaTempos::proximoPrazoMs() const {
    if (m_prazoAbrir.has_value() && m_prazoFechar.has_value()) {
      return std::min(*m_prazoAbrir, *m_prazoFechar);
    }
    return m_prazoAbrir.has_value() ? m_prazoAbrir : m_prazoFechar;
  }

} // namespace shell::dock
