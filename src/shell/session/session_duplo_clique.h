#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// Norvald OS (20/12/2026, F2): confirmação da tela de bloqueio. Lá nenhum painel pode abrir (a sessão está
// travada pelo ext-session-lock), então desligar/reiniciar/sair exigem o mesmo pedido duas vezes seguidas.
class SessionDuploClique {
public:
  static constexpr std::int64_t kJanelaMs = 5000;

  // Primeira chamada de uma ação arma e devolve false; a segunda, da mesma ação dentro da janela, devolve true
  // e desarma. Outra ação ou janela vencida rearma com a nova.
  bool confirma(std::string_view acao, std::int64_t agoraMs);

private:
  std::string m_acao;
  std::int64_t m_armadaEmMs = 0;
};
