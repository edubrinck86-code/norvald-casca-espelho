#pragma once

#include <functional>

class InputArea;

namespace norvald {

  // O que as páginas do Cofre pedem a quem as mostra (a Central ou a janela do app Cofre).
  struct CofreTelaGanchos {
    std::function<void()> refazer; // reconstrói a página, depois do evento
    std::function<void()> arrumar; // só mede de novo: um pedaço da página mudou
    std::function<void(InputArea*)> focar;
  };

} // namespace norvald
