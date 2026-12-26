#pragma once

// Norvald OS (14/12/2026): token do Google pelas Contas on-line do GNOME, direto pelo D-Bus.
// A Noctalia só traz o Google pelo broker api.noctalia.dev, que renova o acesso no servidor deles: recusado por ele.
// As Contas on-line já guardam a autorização (agenda, tarefas, e-mail) no chaveiro do Mac e falam só com o Google.

#include <chrono>
#include <functional>
#include <memory>
#include <string>

class SessionBus;

namespace sdbus {
  class IProxy;
}

namespace norvald {

  class GoaToken {
  public:
    using Resposta = std::function<void(bool ok, std::string token)>;

    explicit GoaToken(SessionBus& bus);
    ~GoaToken();

    GoaToken(const GoaToken&) = delete;
    GoaToken& operator=(const GoaToken&) = delete;

    // Reaproveita o token enquanto ele vale mais de 1 min; senão pede um novo às Contas on-line.
    void pedir(Resposta cb);

    // Depois de um 401: o próximo pedido busca outro token.
    void esquecer() noexcept;

  private:
    void acharConta(Resposta cb);
    void pedirToken(Resposta cb);

    SessionBus& m_bus;
    std::unique_ptr<sdbus::IProxy> m_raiz;
    std::unique_ptr<sdbus::IProxy> m_conta;
    std::string m_token;
    std::chrono::steady_clock::time_point m_validade{};
  };

} // namespace norvald
