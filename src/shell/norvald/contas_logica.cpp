#include "shell/norvald/contas_logica.h"

#include <algorithm>

namespace norvald {

  std::string ContasLogica::rotulo(const ContaOnline& conta) {
    return conta.identidade.empty() ? conta.provedor : conta.provedor + " · " + conta.identidade;
  }

  std::string ContasLogica::subtitulo(const ContaOnline& conta) {
    if (conta.precisaLogin) {
      return "Precisa entrar de novo";
    }
    std::string usos;
    for (const auto& u : conta.usos) {
      usos += (usos.empty() ? "" : ", ") + u;
    }
    return usos.empty() ? "Conectada" : "Usada em: " + usos;
  }

  bool ContasLogica::caminhoValido(std::string_view caminho) {
    constexpr std::string_view prefixo = "/org/gnome/OnlineAccounts/Accounts/";
    if (!caminho.starts_with(prefixo) || caminho.size() == prefixo.size()) {
      return false;
    }
    return std::ranges::all_of(caminho.substr(prefixo.size()), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
  }

  std::string ContasLogica::avisoReconexao(bool ok) {
    return ok ? "Conta reconectada."
              : "Esta conta precisa do login no navegador: abri as Contas on-line do GNOME para entrar de novo.";
  }

  std::vector<std::string> ContasLogica::comandoJanela() {
    return {"env", "XDG_CURRENT_DESKTOP=GNOME", "gnome-control-center", "online-accounts"};
  }

  int ContasLogica::contasComAtencao(const std::vector<ContaOnline>& contas) {
    return static_cast<int>(std::ranges::count_if(contas, [](const ContaOnline& c) { return c.precisaLogin; }));
  }

} // namespace norvald
