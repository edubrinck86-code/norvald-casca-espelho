#pragma once

// O cofre aberto, visto pela casca: o passe e a decisão que ficou esperando a senha. Vale para a tela e para o aviso.

#include "shell/norvald/cofre_tarefa.h"

#include <cstdint>
#include <optional>
#include <string>

namespace norvald {

  struct CofreDecisaoPendente {
    std::uint64_t pedido = 0;
    std::string decisao; // "uma_vez" ou "sempre"
    std::string frase;   // "Robô usar OpenRouter"
  };

  class CofreSessao {
  public:
    static CofreSessao& unica() {
      static CofreSessao s;
      return s;
    }
    ~CofreSessao() { zerarTexto(passe); }
    CofreSessao(const CofreSessao&) = delete;
    CofreSessao& operator=(const CofreSessao&) = delete;

    std::string passe;
    std::optional<CofreDecisaoPendente> pendente;

  private:
    CofreSessao() = default;
  };

} // namespace norvald
