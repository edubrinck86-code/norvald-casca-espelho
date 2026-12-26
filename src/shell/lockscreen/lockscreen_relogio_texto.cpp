#include "shell/lockscreen/lockscreen_relogio_texto.h"

#include <array>
#include <format>

namespace lockscreen::relogio_texto {

  namespace {
    constexpr std::array<const char*, 7> kDias = {"domingo",       "segunda-feira", "terça-feira", "quarta-feira",
                                                  "quinta-feira", "sexta-feira",   "sábado"};
    constexpr std::array<const char*, 12> kMeses = {"janeiro", "fevereiro", "março",    "abril",   "maio",     "junho",
                                                    "julho",   "agosto",    "setembro", "outubro", "novembro", "dezembro"};
  } // namespace

  std::string hora(const std::tm& tm) { return std::format("{:02}:{:02}", tm.tm_hour, tm.tm_min); }

  std::string dataExtensa(const std::tm& tm) {
    const auto dia = static_cast<std::size_t>(((tm.tm_wday % 7) + 7) % 7);
    const auto mes = static_cast<std::size_t>(((tm.tm_mon % 12) + 12) % 12);
    return std::format("{}, {} de {}", kDias[dia], tm.tm_mday, kMeses[mes]);
  }

  std::chrono::milliseconds ateProximoMinuto(std::time_t agora) {
    const auto segundos = static_cast<long>(((agora % 60) + 60) % 60);
    return std::chrono::milliseconds((60 - segundos) * 1000 + 500);
  }

} // namespace lockscreen::relogio_texto
