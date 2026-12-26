#pragma once

// Norvald OS (21/12/2026, UX v4, frente U9): as curvas e os tempos dos efeitos do protótipo v4
// (prototipo-noctalia-v4.html, bloco "v4 · efeitos"). Só conta, sem tela: o que mexe nos nós está em efeito_toque.*.

namespace norvald::efeito {

  inline constexpr float kCascataPassoMs = 40.0F;  // atraso entre blocos (nth-child 2, 3, 4+ do protótipo)
  inline constexpr float kCascataMaxPassos = 3.0F; // a partir do 4º bloco o atraso para de crescer (120 ms)
  inline constexpr float kCascataDuracaoMs = 240.0F;
  inline constexpr float kCascataDeslocamento = 6.0F; // px que o bloco sobe ao chegar (@keyframes onda)
  inline constexpr float kContadorMs = 600.0F;        // número da bateria sobe de 0
  inline constexpr float kConclusaoMs = 1400.0F;      // botão principal fica verde-escuro antes de voltar
  inline constexpr float kAnelMs = 600.0F;            // anel de cobre da busca (@keyframes anel)
  inline constexpr float kApertoEscala = 0.96F;       // button:active
  inline constexpr float kMolaMs = 320.0F;

  // cubic-bezier(x1, y1, x2, y2) do CSS, por bisseção; t em [0, 1]
  [[nodiscard]] float bezier(float x1, float y1, float x2, float y2, float t);
  // --ease: cubic-bezier(.22,1,.36,1), saída forte e sem passar de 1
  [[nodiscard]] float entradaForte(float t);
  // --mola: cubic-bezier(.34,1.56,.64,1), passa de 1 e assenta
  [[nodiscard]] float mola(float t);

  // A mola da ilha (25/12/2026, quique Leve): zeta .74 passa uns 3% e assenta; painel cheio .88, quase sem passar.
  inline constexpr float kMolaIlhaMs = 620.0F;
  inline constexpr float kZetaLeve = 0.74F;
  inline constexpr float kZetaPainel = 0.88F;
  // posição em `t` (0..1 de kMolaIlhaMs); termina em 1 exato
  [[nodiscard]] float molaDaIlha(float t, float zeta);

  // atraso do bloco `indice` (0, 40, 80, 120, 120, …)
  [[nodiscard]] float atrasoCascata(int indice);
  // 0..1 do bloco `indice` com `ms` desde a abertura (0 antes do atraso, 1 depois de atraso + duração)
  [[nodiscard]] float progressoCascata(float ms, int indice);
  // duração total da cascata de `blocos` blocos
  [[nodiscard]] float duracaoCascata(int blocos);

  // valor inteiro do contador em `ms` (0 em 0, `alvo` a partir de kContadorMs; nunca passa do alvo)
  [[nodiscard]] int valorContador(float ms, int alvo);

} // namespace norvald::efeito
