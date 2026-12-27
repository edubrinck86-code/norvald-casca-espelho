#include "shell/norvald/espiada_maquina.h"

namespace norvald::espiada {

  void Maquina::pilulaEntrou(std::int64_t t) {
    m_pilulaDentro = true;
    m_foraDesde.reset();
    if (!m_espiando) {
      m_ultimoMovimento = t;
    }
  }

  void Maquina::pilulaMoveu(std::int64_t t) {
    m_pilulaDentro = true;
    if (!m_espiando) {
      m_ultimoMovimento = t; // "parado" = sem mover por intencaoMs
    }
  }

  void Maquina::pilulaSaiu(std::int64_t t) {
    m_pilulaDentro = false;
    m_ultimoMovimento.reset();
    if (m_espiando && !m_painelDentro) {
      m_foraDesde = t;
    }
  }

  void Maquina::painelEntrou() {
    m_painelDentro = true;
    m_foraDesde.reset();
  }

  void Maquina::painelSaiu(std::int64_t t) {
    m_painelDentro = false;
    if (m_espiando && !m_pilulaDentro) {
      m_foraDesde = t;
    }
  }

  void Maquina::fechadaDeFora() noexcept {
    m_espiando = false;
    m_painelDentro = false;
    m_ultimoMovimento.reset();
    m_foraDesde.reset();
  }

  std::optional<std::int64_t> Maquina::prazo() const noexcept {
    if (m_espiando) {
      return !m_pilulaDentro && !m_painelDentro && m_foraDesde.has_value()
          ? std::optional{*m_foraDesde + m_tempos.folgaMs}
          : std::nullopt;
    }
    return m_pilulaDentro && m_ultimoMovimento.has_value() && !m_outroPainel
        ? std::optional{*m_ultimoMovimento + m_tempos.intencaoMs}
        : std::nullopt;
  }

  Acao Maquina::avancar(std::int64_t t) noexcept {
    const auto limite = prazo();
    if (!limite.has_value() || t < *limite) {
      return Acao::Nenhuma;
    }
    m_espiando = !m_espiando;
    m_ultimoMovimento.reset();
    m_foraDesde.reset();
    return m_espiando ? Acao::Espiar : Acao::Recolher;
  }

} // namespace norvald::espiada
