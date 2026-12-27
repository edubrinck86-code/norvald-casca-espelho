#pragma once

// Norvald OS (18/12/2026): o que a tela Armazenamento guarda entre uma pintura e outra. A medição roda numa thread e
// a tela se refaz a cada clique; sem isto ela mediria de novo (e travaria) a cada reconstrução.

#include "shell/norvald/armazenamento_medidor.h"

#include <chrono>
#include <cstdint>
#include <string>

namespace norvald {

  struct ArmazenamentoEstado {
    bool medido = false;
    bool medindo = false;
    bool limpando = false;
    bool confirmaLimpar = false; // "Limpar cache" pede um segundo clique
    std::uint64_t downloads = 0;
    std::uint64_t documentos = 0;
    std::uint64_t motor = 0;
    std::uint64_t cache = 0;
    std::uint64_t cacheApagavel = 0; // parte do cache que "Limpar cache" apaga de fato (a lista, não a pasta inteira)
    UsoDoDisco disco;
    std::string aviso; // "Liberou 1,2 GB" depois de limpar; some na próxima medição
    std::chrono::steady_clock::time_point quando{};
  };

} // namespace norvald
