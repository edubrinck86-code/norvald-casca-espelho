#include "shell/session/session_confirmacao.h"

namespace norvald {

  bool sessaoPedeConfirmacao(std::string_view acao) {
    return acao == "shutdown" || acao == "reboot" || acao == "reboot_uefi" || acao == "logout";
  }

  std::optional<TextoConfirmacao> textoConfirmacao(std::string_view acao) {
    // O aviso é o mesmo nos quatro: os apps abertos não são fechados com cuidado (o logout do Wayfire é
    // loginctl terminate-session), então o que não foi salvo se perde.
    constexpr const char* kAviso = "Os apps abertos serão fechados. Salve o que estiver em andamento antes.";
    if (acao == "shutdown") {
      return TextoConfirmacao{"Desligar o computador?", kAviso, "Desligar", "shutdown"};
    }
    if (acao == "reboot") {
      return TextoConfirmacao{"Reiniciar o computador?", kAviso, "Reiniciar", "reboot"};
    }
    if (acao == "reboot_uefi") {
      return TextoConfirmacao{
          "Reiniciar para a configuração da placa?",
          "O computador reinicia direto na tela da BIOS/UEFI. Os apps abertos serão fechados.", "Reiniciar", "reboot-uefi"
      };
    }
    if (acao == "logout") {
      return TextoConfirmacao{
          "Sair da sessão?", "Os apps abertos serão fechados e você volta para a tela de entrada.", "Sair", "logout"
      };
    }
    return std::nullopt;
  }

} // namespace norvald
