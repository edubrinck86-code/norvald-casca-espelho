#pragma once

// Norvald OS (21/12/2026, UX v4, frente U9): os efeitos de gesto do protótipo v4 aplicados nos nós da casca.
// Nada roda parado: toda animação nasce de um gesto (abrir, apertar, trocar, focar) e termina sozinha.
// Respeita "reduzir movimento" (MotionService): sem movimento, o estado final vem direto.

#include <cstdint>
#include <functional>

class AnimationManager;
class Button;
class Flex;
class Node;

namespace norvald::efeito {

  // Os filhos de `pai` entram em ondas curtas (opacidade + 6 px para cima), 40 ms entre blocos.
  // `porGrupo`: quantos filhos formam um bloco (8 para uma fileira da grade de apps; 1 nos painéis).
  // `escala` é o contentScale do painel. Devolve o id para cancelar (0 = nada a cancelar).
  std::uint32_t cascata(AnimationManager* anim, Node* pai, float escala, int porGrupo = 1);

  // button:active: afunda a .96 ao apertar e volta com mola ao soltar. `quadro`, se houver, estica (a "bolinha"
  // do toggle): 1.10 × .92 ao apertar, mola ao soltar.
  void aperto(AnimationManager* anim, Node* cartao, Node* quadro, bool apertado);

  // o interruptor mudou de estado: o quadro volta de .84 com mola
  void assenta(AnimationManager* anim, Node* quadro);

  // o botão principal vira verde-escuro por 1,4 s e volta ao cobre; o secundário não muda
  void concluir(AnimationManager* anim, Button* botao);

  // liga o aperto (.96) a um botão. `anim` é lido na hora do gesto (o painel pode trocar de gerenciador).
  void prepararBotao(std::function<AnimationManager*()> anim, Button& botao);

  // anel de cobre ao focar a busca: 2 px a .45 que se apagam em 600 ms (uma vez por foco). `aoFim` volta a borda.
  void anel(AnimationManager* anim, Flex* campo, std::function<void()> aoFim);

  // o número sobe de 0 até `alvo` em 600 ms; `mostrar` recebe cada valor inteiro. Devolve o id.
  std::uint32_t contar(AnimationManager* anim, const void* dono, int alvo, std::function<void(int)> mostrar,
                       std::function<void()> aoFim);

} // namespace norvald::efeito
