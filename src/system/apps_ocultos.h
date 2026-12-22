#pragma once

#include <string_view>

// 20/12/2026 (G7): ids de .desktop que o lançador e a grade não mostram por padrão. Fica no código (e não só em
// ~/.local) para que contas novas e a instalação de outra pessoa herdem a lista. Só esconde: o pacote continua
// instalado e o app abre por Exec direto.
bool appOculto(std::string_view id);
