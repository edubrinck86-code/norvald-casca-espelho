#pragma once

// Norvald OS (14/12/2026): as contas das Contas on-line do GNOME, para a aba "Contas conectadas" do Cofre.
// Lê (nome, conta e o que está ligado) e tenta renovar a credencial (EnsureCredentials). Adicionar conta e o login
// pelo navegador continuam na janela das Contas on-line do GNOME (decisão 20/12, até o framework). Separado do
// GoaToken: um pega o token, este mostra e reconecta.

#include <functional>
#include <memory>
#include <string>
#include <vector>

class SessionBus;

namespace sdbus {
  class IProxy;
}

namespace norvald {

  struct ContaOnline {
    std::string caminho;    // objeto D-Bus da conta (/org/gnome/OnlineAccounts/Accounts/account_...)
    std::string provedor;   // "Google"
    std::string identidade; // o endereço da conta
    bool precisaLogin = false;
    std::vector<std::string> usos; // "Agenda", "Tarefas", "E-mail", "Arquivos"…
  };

  class ContasOnline {
  public:
    using Resposta = std::function<void(bool ok, std::vector<ContaOnline> contas)>;

    explicit ContasOnline(SessionBus& bus);
    ~ContasOnline();

    ContasOnline(const ContasOnline&) = delete;
    ContasOnline& operator=(const ContasOnline&) = delete;

    void listar(Resposta cb);

    // Pede às Contas on-line que renovem a credencial da conta. Falha quando só o login no navegador resolve.
    using RespostaReconexao = std::function<void(bool ok, std::string erro)>;
    void reconectar(const std::string& caminho, RespostaReconexao cb);

  private:
    SessionBus& m_bus;
    std::unique_ptr<sdbus::IProxy> m_raiz;
    std::unique_ptr<sdbus::IProxy> m_conta; // só uma reconexão por vez
    bool m_reconectando = false;
  };

} // namespace norvald
