#pragma once

#include "shell/entrada/opcoes_entrada.h"

namespace norvald::entrada {

  // códigos de saída que o vigia (norvald-entrada-sessao) entende
  inline constexpr int kSaidaSessaoIniciada = 0;
  inline constexpr int kSaidaFalha = 1;
  inline constexpr int kSaidaTelaDeTexto = 10;

  // `noctalia greeter [opções]`
  int runCli(int argc, char* argv[]);

} // namespace norvald::entrada
