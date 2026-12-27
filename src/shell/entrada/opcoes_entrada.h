#pragma once

#include "shell/entrada/recado_entrada.h"

#include <filesystem>
#include <string>

namespace norvald::entrada {

  struct OpcoesEntrada {
    std::string socket;                                             // $GREETD_SOCK
    std::filesystem::path aparencia = "/usr/local/share/norvald-entrada";
    std::filesystem::path pessoas = RecadoEntrada::kPasta;
    std::filesystem::path estado;                                   // onde deixar as marcas para o vigia
    std::filesystem::path passwd = "/etc/passwd";
    std::string usuario;
    std::string sessao = "wayfire";
    bool ensaio = false;                                            // não desliga nem reinicia de verdade
  };

} // namespace norvald::entrada
