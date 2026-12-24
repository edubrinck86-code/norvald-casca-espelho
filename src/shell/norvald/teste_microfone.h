#pragma once

// Norvald OS (18/12/2026): teste do microfone da página Som. Grava 3 segundos do aparelho de entrada padrão e toca de
// volta; quem ouve a própria voz sabe que o microfone e a saída funcionam. A execução de processos é injetada para o
// teste rodar sem PipeWire; o executor chama "terminou" sempre na thread principal.

#include <functional>
#include <string>
#include <vector>

namespace norvald {

  class TesteMicrofone {
  public:
    enum class Fase { Parado, Gravando, Tocando };
    static constexpr int kSegundos = 3;

    using Terminou = std::function<void(int codigoDeSaida)>;
    using Executor = std::function<void(std::vector<std::string> args, Terminou terminou)>;

    explicit TesteMicrofone(Executor executor, std::string arquivo = arquivoPadrao());

    Fase fase() const { return m_fase; }
    // texto do último erro; vazio se o último teste deu certo
    const std::string& erro() const { return m_erro; }
    // false se já há um teste em andamento
    bool iniciar(std::function<void()> aoMudar);

    static std::string arquivoPadrao();
    static std::vector<std::string> comandoGravar(const std::string& arquivo);
    static std::vector<std::string> comandoTocar(const std::string& arquivo);

  private:
    void mudar(Fase f);

    Executor m_executor;
    std::string m_arquivo;
    Fase m_fase = Fase::Parado;
    std::string m_erro;
    std::function<void()> m_aoMudar;
  };

} // namespace norvald
