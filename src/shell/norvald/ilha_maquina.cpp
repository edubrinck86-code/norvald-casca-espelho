#include "shell/norvald/ilha_maquina.h"

namespace norvald {

  void IlhaMaquina::zerarIntencao() noexcept {
    m_ultimoMovimento.reset();
    m_foraDesde.reset();
  }

  void IlhaMaquina::pilulaEntrou(std::int64_t t) {
    m_pilulaDentro = true;
    m_foraDesde.reset();
    if (m_estado == IlhaEstado::Compacta) {
      m_ultimoMovimento = t;
    }
  }

  void IlhaMaquina::pilulaMoveu(std::int64_t t) {
    m_pilulaDentro = true;
    if (m_estado == IlhaEstado::Compacta) {
      m_ultimoMovimento = t; // "parado" = sem mover por intencaoMs
    }
  }

  void IlhaMaquina::pilulaSaiu(std::int64_t t) {
    m_pilulaDentro = false;
    m_ultimoMovimento.reset();
    if (m_estado == IlhaEstado::Espiada && !m_painelDentro) {
      m_foraDesde = t;
    }
  }

  void IlhaMaquina::painelEntrou(std::int64_t /*t*/) {
    m_painelDentro = true;
    m_foraDesde.reset();
  }

  void IlhaMaquina::painelSaiu(std::int64_t t) {
    m_painelDentro = false;
    if (m_estado == IlhaEstado::Espiada && !m_pilulaDentro) {
      m_foraDesde = t;
    }
  }

  void IlhaMaquina::meioAberto() noexcept {
    m_estado = IlhaEstado::Aberta;
    m_painelDentro = false;
    zerarIntencao();
  }

  void IlhaMaquina::meioFechado() noexcept {
    // com o mouse ainda na pílula, só espia de novo depois de um movimento novo
    if (m_estado == IlhaEstado::Aberta) {
      m_estado = IlhaEstado::Compacta;
      zerarIntencao();
    }
  }

  void IlhaMaquina::buscaAberta() noexcept {
    m_estado = IlhaEstado::Busca;
    m_painelDentro = false;
    zerarIntencao();
  }

  void IlhaMaquina::buscaFechada() noexcept {
    if (m_estado == IlhaEstado::Busca) {
      m_estado = IlhaEstado::Compacta;
      zerarIntencao();
    }
  }

  void IlhaMaquina::espiadaFechadaDeFora() noexcept {
    if (m_estado == IlhaEstado::Espiada) {
      m_estado = IlhaEstado::Compacta;
      m_painelDentro = false;
      zerarIntencao();
    }
  }

  std::optional<std::int64_t> IlhaMaquina::prazo() const noexcept {
    switch (m_estado) {
    case IlhaEstado::Compacta:
      if (m_pilulaDentro && m_ultimoMovimento.has_value() && !m_outroPainel) {
        return *m_ultimoMovimento + m_tempos.intencaoMs;
      }
      return std::nullopt;
    case IlhaEstado::Espiada:
      if (!m_pilulaDentro && !m_painelDentro && m_foraDesde.has_value()) {
        return *m_foraDesde + m_tempos.folgaMs;
      }
      return std::nullopt;
    case IlhaEstado::Aberta:
    case IlhaEstado::Busca:
      return std::nullopt;
    }
    return std::nullopt;
  }

  IlhaAcao IlhaMaquina::avancar(std::int64_t t) noexcept {
    const auto limite = prazo();
    if (!limite.has_value() || t < *limite) {
      return IlhaAcao::Nenhuma;
    }
    if (m_estado == IlhaEstado::Compacta) {
      m_estado = IlhaEstado::Espiada;
      zerarIntencao();
      return IlhaAcao::Espiar;
    }
    m_estado = IlhaEstado::Compacta;
    zerarIntencao();
    return IlhaAcao::Recolher;
  }

} // namespace norvald
