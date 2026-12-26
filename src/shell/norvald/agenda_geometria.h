#pragma once

// Norvald OS: a conta da grade da Agenda (sem tela): colunas dos eventos simultâneos, faixas dos de dia inteiro,
// hora ↔ pixel e o arrasto em passos de 15 minutos.

#include <span>
#include <vector>

namespace norvald::agenda {

  inline constexpr int kMinutosDoDia = 24 * 60;
  inline constexpr int kPasso = 15;

  struct Trecho {
    int inicio = 0; // minutos desde a meia-noite
    int fim = 0;
  };

  struct Coluna {
    int coluna = 0;
    int total = 1; // colunas do grupo que se sobrepõe
  };

  // Mesma ordem da entrada. minimo = duração visual mínima (um bloco baixo ainda ocupa espaço).
  [[nodiscard]] std::vector<Coluna> colunasSimultaneas(std::span<const Trecho> trechos, int minimo = 20);

  struct Barra {
    int primeiro = 0; // índice do dia na linha
    int ultimo = 0;
  };
  // Linha (0, 1, 2…) de cada barra de dia inteiro, sem sobrepor.
  [[nodiscard]] std::vector<int> faixasDeBarras(std::span<const Barra> barras);

  [[nodiscard]] float yDoMinuto(int minuto, float alturaHora) noexcept;
  [[nodiscard]] int minutoDoY(float y, float alturaHora) noexcept; // preso em [0, 1440]
  [[nodiscard]] int arredondar(int minuto, int passo = kPasso) noexcept; // para o mais perto
  [[nodiscard]] int arredondarAbaixo(int minuto, int passo = kPasso) noexcept;

  // Arrastar no vazio: do minuto apertado ao solto, em qualquer direção; no mínimo um passo.
  [[nodiscard]] Trecho arrastoCriar(int apertado, int solto) noexcept;
  // Mover mantém a duração e não sai do dia.
  [[nodiscard]] Trecho arrastoMover(Trecho t, int delta) noexcept;
  // Esticar pela borda de baixo.
  [[nodiscard]] Trecho arrastoEsticar(Trecho t, int delta) noexcept;

} // namespace norvald::agenda
