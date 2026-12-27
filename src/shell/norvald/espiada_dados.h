#pragma once

// Norvald: o que a espiada diz, sem tela, para poder testar: o próximo compromisso, o tempo da faixa e o tom do aviso.

#include "calendar/calendar_types.h"
#include "notification/notification.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace norvald::espiada {

  struct Proximo {
    bool ha = false;
    std::string titulo;
    std::string numero;        // "15"
    std::string unidade;       // "min", "h", "dias"
    std::string horario;       // "Das 18:35 às 19:35"
    std::string depois;        // "Depois, às 21:00, Filme na sala"; vazio se não há
    float fracaoDaHora = 0.0F; // parte da última hora que ainda falta
  };
  // o compromisso em andamento ou o que começa primeiro; ignora recusados e os de dia todo
  Proximo proximo(const std::vector<CalendarEvent>& eventos, std::chrono::system_clock::time_point agora);

  // só mostra, não controla (22/12, ele). Sem duração (rádio, ao vivo) não há barra.
  struct Tempo {
    std::string passado;
    std::string total;
    float fracao = 0.0F;
    bool ha = false;
  };
  Tempo tempo(std::int64_t posicaoUs, std::int64_t duracaoUs);

  // "Urgente" só para o que o app marca como crítico: assunto de e-mail dizendo urgente é isca.
  enum class Tom : std::uint8_t { Comum, Zap, Urgente };
  Tom tom(const Notification& aviso);

} // namespace norvald::espiada
