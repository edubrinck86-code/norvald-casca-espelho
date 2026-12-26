#pragma once

// 20/12/2026 (F6): a ficha do clima da ilha (protótipo v3, aprovada em 15/12): aberta pelo clique no chip do clima,
// com a temperatura, sensação, umidade, vento, UV, nascer e pôr do sol, as próximas horas e os próximos dias.
// A parte que decide o que mostrar (próximas horas, hora do ISO) fica separada para ser testada.

#include "system/weather_service.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class Flex;

namespace norvald {

  // As próximas `n` horas da previsão a partir da hora de `agoraIso` ("2026-12-20T14:37"), inclusive a hora atual.
  // A Open-Meteo devolve as horas em ISO local sem fuso, então comparar o texto até a hora basta.
  std::vector<WeatherForecastHour> proximasHoras(const std::vector<WeatherForecastHour>& horas,
                                                 const std::string& agoraIso, std::size_t n);

  // "2026-12-20T05:41" -> "05:41"; sem "T" devolve vazio
  std::string horaDoIso(const std::string& iso);

  // "2026-12-21" -> "seg." (dia da semana abreviado, sem depender de fuso)
  std::string diaDaSemanaCurto(const std::string& dataIso);

  // "Nublado, chuva às 21 h"; já chovendo ou sem chuva à vista, só o tempo de agora
  std::string tituloDoClima(const std::vector<WeatherForecastHour>& horas, int codigoAgora);

  // A ficha pronta; quem fecha é o segundo clique no clima da pílula.
  std::unique_ptr<Flex> montarFichaClima(const WeatherService& clima, float escala);

} // namespace norvald
