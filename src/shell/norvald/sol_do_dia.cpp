#include "shell/norvald/sol_do_dia.h"


#include <cmath>
#include <numbers>

namespace norvald {

  namespace {

    constexpr double kGraus = std::numbers::pi / 180.0;

    // dias desde 1970-01-01 de uma data civil (algoritmo de Howard Hinnant)
    long diasDesde1970(int a, int m, int d) {
      a -= m <= 2 ? 1 : 0;
      const long era = (a >= 0 ? a : a - 399) / 400;
      const long ano = a - era * 400;
      const long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
      const long doe = ano * 365 + ano / 4 - ano / 100 + doy;
      return era * 146097 + doe - 719468;
    }

    double normalizar(double min) {
      min = std::fmod(min, 1440.0);
      return min < 0 ? min + 1440.0 : min;
    }

  } // namespace

  std::optional<EventosDoSol> SolDoDia::calcular(int ano, int mes, int dia, double latitude, double longitude,
                                                 int desvioUtcSegundos) {
    // n: dias desde 2000-01-01 12:00 (UTC) até o meio-dia UTC da data, mais o ajuste de 0,0008 da fórmula
    const long d2000 = diasDesde1970(ano, mes, dia) - 10957;
    const double n = static_cast<double>(d2000) + 0.0008;
    const double jEst = n - longitude / 360.0; // longitude leste negativa na fórmula: l_w = -longitude
    const double m = std::fmod(357.5291 + 0.98560028 * jEst, 360.0) * kGraus;
    const double c = 1.9148 * std::sin(m) + 0.0200 * std::sin(2 * m) + 0.0003 * std::sin(3 * m);
    const double lambda = std::fmod(std::fmod(m / kGraus + c + 180.0 + 102.9372, 360.0), 360.0) * kGraus;
    const double transito = jEst + 0.0053 * std::sin(m) - 0.0069 * std::sin(2 * lambda); // dias desde 2000-01-01 12 h
    const double senDecl = std::sin(lambda) * std::sin(23.4397 * kGraus);
    const double cosDecl = std::cos(std::asin(senDecl));
    const double fi = latitude * kGraus;
    const double cosW = (std::sin(-0.833 * kGraus) - std::sin(fi) * senDecl) / (std::cos(fi) * cosDecl);
    if (cosW < -1.0 || cosW > 1.0) {
      return std::nullopt; // sol da meia-noite ou noite polar
    }
    const double w = std::acos(cosW) / kGraus; // graus de ângulo horário
    // dias desde 12 h UTC da data (d2000 é o dia inteiro): 12 h UTC = 720 min
    const double deslocUtc = static_cast<double>(desvioUtcSegundos) / 60.0;
    const double transitoMin = (transito - static_cast<double>(d2000)) * 1440.0 + 720.0;
    const double meiaJanela = w / 360.0 * 1440.0;
    return EventosDoSol{.nascerMin = normalizar(transitoMin - meiaJanela + deslocUtc),
                        .porMin = normalizar(transitoMin + meiaJanela + deslocUtc)};
  }

  Periodo SolDoDia::periodo(double minutoLocal, const EventosDoSol& sol) noexcept {
    if (minutoLocal >= sol.nascerMin - 20.0 && minutoLocal < sol.nascerMin + 150.0) {
      return Periodo::Amanhecer;
    }
    if (minutoLocal >= sol.nascerMin + 150.0 && minutoLocal < sol.porMin - 90.0) {
      return Periodo::Dia;
    }
    if (minutoLocal >= sol.porMin - 90.0 && minutoLocal < sol.porMin + 30.0) {
      return Periodo::Entardecer;
    }
    return Periodo::Noite;
  }

} // namespace norvald
