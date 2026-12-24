#pragma once

// 24/12/2026: olha as janelas uma vez por minuto e, com a memória apertada, pede ao Linux que recolha metade do que
// ocupa o app escondido há mais de 15 minutos (o Linux escolhe o que ele menos usa). O app continua rodando.

#include "core/timer_manager.h"
#include "shell/norvald/apps_esquecidos_logica.h"

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace norvald {

  class AppsEsquecidos {
  public:
    void iniciar();

  private:
    void passo();

    AppsEsquecidosLogica m_logica;
    std::map<std::string, long long> m_cpuAntes; // grupo → microssegundos de processador
    std::shared_ptr<std::atomic<bool>> m_recolhendo = std::make_shared<std::atomic<bool>>(false);
    Timer m_timer;
  };

} // namespace norvald
