#pragma once

#include <optional>
#include <string>
#include <string_view>

// Norvald OS (20/12/2026, frente F2): quais ações de sessão exigem a janela de confirmação e o que ela diz.
// Decisão dele em 15/12 ("à prova de idiotas"): desligar, reiniciar e sair nunca disparam num clique só.
// Em 19/12 às 20:13 o log mostrou um desligamento direto (sem janela) pelo painel de sessão.
namespace norvald {

  struct TextoConfirmacao {
    std::string titulo;
    std::string corpo;
    std::string rotuloConfirmar;
    std::string glyph;
  };

  // acao: o nome da configuração ("shutdown", "reboot", "reboot_uefi", "logout"); o IPC traz com hífen e já chega
  // canonicalizado pelo runner. Bloquear e suspender voltam com um toque, por isso não pedem nada.
  bool sessaoPedeConfirmacao(std::string_view acao);

  std::optional<TextoConfirmacao> textoConfirmacao(std::string_view acao);

} // namespace norvald
