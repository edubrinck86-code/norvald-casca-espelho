#pragma once

// Norvald: busca nos nossos apps o que a página da ilha mostra. O app responde num processo à parte (--porta) e a barra
// nunca espera por ele; o que veio da última vez continua na tela até chegar o novo.

#include "shell/norvald/ilha_apps.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace norvald::ilha {

  class LeituraDosApps {
  public:
    explicit LeituraDosApps(std::function<void()> aoMudar);
    ~LeituraDosApps();

    void atualizar();
    void assentar(); // a ilha abriu de novo: as feitas descem para o fim
    void concluir(const std::string& id, bool feita);

    [[nodiscard]] const Tarefas& tarefas() const { return m_tarefas; }
    [[nodiscard]] const Correio& correio() const { return m_correio; }
    [[nodiscard]] bool lendo() const { return m_lendo; }
    [[nodiscard]] const std::string& recado() const { return m_recado; } // a marca que não chegou ao app

    // abre o app fora da barra: reiniciar a barra não pode fechar a janela da pessoa
    static void abrir(const std::string& app, const std::string& oque = {});

  private:
    void lerTarefasDoApp();
    void pedir(const std::string& pedido, std::function<void(bool, const std::string&)> volta);
    Tarefa* achar(const std::string& id);

    std::function<void()> m_aoMudar;
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
    Tarefas m_tarefas;
    Correio m_correio;
    std::string m_recado;
    bool m_lendo = false;
    int m_marcando = 0; // resposta pedida antes da marca traria a tarefa de volta como aberta
    unsigned m_vez = 0;
  };

} // namespace norvald::ilha
