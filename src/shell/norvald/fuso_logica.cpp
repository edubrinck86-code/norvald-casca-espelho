#include "shell/norvald/fuso_logica.h"

#include "config/config_types.h"
#include "system/day_night_schedule.h"

#include <cstdlib>
#include <format>

namespace chr = std::chrono;

std::optional<norvald::LeituraDoFuso> norvald::lerFuso(const CidadeDoFuso& cidade, const chr::time_zone& local,
                                                       chr::system_clock::time_point agora) {
  const chr::time_zone* zona = nullptr;
  try {
    zona = chr::locate_zone(cidade.zona);
  } catch (const std::runtime_error&) {
    return std::nullopt;
  }
  const auto instante = chr::floor<chr::seconds>(agora);
  const auto la = zona->to_local(instante);
  const auto aqui = local.to_local(instante);
  const auto diaLa = chr::floor<chr::days>(la);
  const chr::hh_mm_ss relogio{chr::floor<chr::minutes>(la - diaLa)};
  const auto desvioLa = zona->get_info(instante).offset;

  LeituraDoFuso l;
  l.hora = static_cast<int>(relogio.hours().count());
  l.minuto = static_cast<int>(relogio.minutes().count());
  l.diferencaMin = static_cast<int>(chr::duration_cast<chr::minutes>(desvioLa - local.get_info(instante).offset).count());
  l.dias = static_cast<int>((diaLa.time_since_epoch() - chr::floor<chr::days>(aqui).time_since_epoch()).count());

  l.dia = !day_night_schedule::evaluate(LocationConfig{}, cidade.latitude, cidade.longitude, agora).night;
  return l;
}

std::string norvald::textoHora(const LeituraDoFuso& l) { return std::format("{:02}:{:02}", l.hora, l.minuto); }

std::string norvald::textoRelacao(const LeituraDoFuso& l) {
  std::string texto = "mesma hora";
  if (l.diferencaMin != 0) {
    const int m = std::abs(l.diferencaMin);
    texto = std::format("{}{} h", l.diferencaMin > 0 ? "+" : "−", m / 60);
    if (m % 60 != 0) texto += std::format(" {:02}", m % 60);
  }
  if (l.dias > 0) texto += " · amanhã";
  if (l.dias < 0) texto += " · ontem";
  return texto;
}
