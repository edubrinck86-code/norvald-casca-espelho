#pragma once

#include "shell/entrada/greetd_cliente.h"
#include "shell/entrada/sessao_entrada.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace norvald::entrada {

  struct ResultadoEntrada {
    enum class Estado : std::uint8_t {
      Iniciada,   // o greetd aceitou: é só sair que a sessão abre
      SenhaErrada,
      Pergunta,   // o PAM pede mais uma resposta (código, senha nova...)
      Falha,
    };
    Estado estado = Estado::Falha;
    std::string mensagem;
    bool secreta = true; // Pergunta: esconder o que for digitado
  };

  // Do usuário e senha até a sessão iniciada. Bloqueia: a tela chama numa linha de execução à parte.
  class FluxoEntrada {
  public:
    explicit FluxoEntrada(std::string caminhoSocket, int limiteSeg = 60)
        : m_socket(std::move(caminhoSocket)), m_limite(limiteSeg) {}

    [[nodiscard]] ResultadoEntrada entrar(const std::string& usuario, std::string_view senha, const Sessao& sessao);
    // só depois de um resultado Pergunta
    [[nodiscard]] ResultadoEntrada responder(std::string_view resposta, const Sessao& sessao);
    void cancelar();

  private:
    [[nodiscard]] ResultadoEntrada seguir(RespostaGreetd r, std::string_view senha, const Sessao& sessao);
    [[nodiscard]] ResultadoEntrada falhar(ResultadoEntrada::Estado estado, std::string mensagem);

    std::string m_socket;
    int m_limite;
    GreetdCliente m_cliente;
    std::string m_avisos; // mensagens info/erro do PAM, mostradas junto do resultado
  };

} // namespace norvald::entrada
