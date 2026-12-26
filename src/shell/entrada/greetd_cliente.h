#pragma once

// Fala o protocolo do greetd: JSON precedido de 4 bytes de tamanho (ordem nativa), em $GREETD_SOCK.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::entrada {

  struct RespostaGreetd {
    enum class Tipo : std::uint8_t { Sucesso, Erro, Pergunta };
    // o que o PAM está pedindo quando Tipo == Pergunta
    enum class Pedido : std::uint8_t { Visivel, Segredo, Info, Aviso };
    Tipo tipo = Tipo::Erro;
    Pedido pedido = Pedido::Info;
    bool erroDeSenha = false;
    std::string texto;
  };

  class GreetdCliente {
  public:
    GreetdCliente() = default;
    ~GreetdCliente() { fechar(); }
    GreetdCliente(const GreetdCliente&) = delete;
    GreetdCliente& operator=(const GreetdCliente&) = delete;

    // limiteSeg: o PAM pode demorar (espera após erro, digital); sem limite a tela ficaria presa para sempre
    [[nodiscard]] bool conectar(const std::string& caminho, int limiteSeg = 60);
    void fechar() noexcept;
    [[nodiscard]] bool conectado() const noexcept { return m_fd >= 0; }

    // nullopt = conexão ou protocolo quebrado (falha() explica); a conexão fica fechada
    [[nodiscard]] std::optional<RespostaGreetd> criarSessao(const std::string& usuario);
    // o segredo só existe no buffer de envio, zerado logo depois do write
    [[nodiscard]] std::optional<RespostaGreetd> responder(std::string_view segredo);
    [[nodiscard]] std::optional<RespostaGreetd> confirmarAviso();
    [[nodiscard]] std::optional<RespostaGreetd>
    iniciarSessao(const std::vector<std::string>& comando, const std::vector<std::string>& ambiente);
    [[nodiscard]] std::optional<RespostaGreetd> cancelar();

    [[nodiscard]] const std::string& falha() const noexcept { return m_falha; }

  private:
    [[nodiscard]] std::optional<RespostaGreetd> trocar(std::string_view corpo);
    [[nodiscard]] bool escrever(const char* dados, std::size_t n);
    [[nodiscard]] bool ler(char* dados, std::size_t n);
    std::nullopt_t quebrou(std::string motivo);

    int m_fd = -1;
    std::string m_falha;
  };

} // namespace norvald::entrada
