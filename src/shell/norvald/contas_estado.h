#pragma once

// Norvald OS (20/12/2026): o que a página "Contas conectadas" lembra entre reconstruções (cada clique refaz a página).

#include <string>

namespace norvald {

  struct ContasEstado {
    std::string reconectando; // caminho da conta em andamento; vazio = nenhuma
    std::string aviso;        // resultado da última reconexão, mostrado abaixo da lista
    bool avisoAmbar = false;
  };

} // namespace norvald
