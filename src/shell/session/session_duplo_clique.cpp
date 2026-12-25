#include "shell/session/session_duplo_clique.h"

bool SessionDuploClique::confirma(std::string_view acao, std::int64_t agoraMs) {
  const bool vale = !m_acao.empty() && m_acao == acao && agoraMs >= m_armadaEmMs && agoraMs - m_armadaEmMs <= kJanelaMs;
  if (vale) {
    m_acao.clear();
    return true;
  }
  m_acao = std::string(acao);
  m_armadaEmMs = agoraMs;
  return false;
}
