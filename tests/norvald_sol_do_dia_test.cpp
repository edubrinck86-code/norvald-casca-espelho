// 20/12/2026: nascer e pôr do sol por coordenada, para o "Segue o dia". Referências: o weather.json do Open-Meteo
// (Planalto Central, 20/12/2026: nascer 05:37, pôr 18:42, UTC-3) e Greenwich no solstício de 2000.
#include "shell/norvald/sol_do_dia.h"
#include "tests/test_check.h"

#include <cmath>

namespace {
  bool perto(double a, double b, double tol) { return std::abs(a - b) <= tol; }
}

int main() {
  using norvald::Periodo;
  using norvald::SolDoDia;

  // Planalto Central, 20/12/2026, UTC-3: tolerância de 4 min contra o Open-Meteo
  const auto vg = SolDoDia::calcular(2026, 12, 20, -16.0, -48.0, -3 * 3600);
  TEST_CHECK(vg.has_value());
  TEST_CHECK(perto(vg->nascerMin, 5 * 60 + 37, 4.0));
  TEST_CHECK(perto(vg->porMin, 18 * 60 + 42, 4.0));

  // Greenwich, solstício de junho de 2000, UTC: nascer ~03:43 e pôr ~20:21
  const auto gw = SolDoDia::calcular(2000, 6, 21, 51.4769, 0.0, 0);
  TEST_CHECK(gw.has_value());
  TEST_CHECK(perto(gw->nascerMin, 3 * 60 + 43, 5.0));
  TEST_CHECK(perto(gw->porMin, 20 * 60 + 21, 5.0));

  // fuso muda só o relógio, não o sol: mesmo lugar em UTC dá 3 h a mais
  const auto utc = SolDoDia::calcular(2026, 12, 20, -16.0, -48.0, 0);
  TEST_CHECK(utc.has_value());
  TEST_CHECK(perto(utc->nascerMin, vg->nascerMin + 180, 0.01));

  // polo no inverno: o sol não nasce
  TEST_CHECK(!SolDoDia::calcular(2026, 12, 20, 80.0, 0.0, 0).has_value());

  // períodos ancorados no sol: iguais aos blocos fixos de antes em Planalto
  TEST_CHECK(SolDoDia::periodo(4 * 60, *vg) == Periodo::Noite);
  TEST_CHECK(SolDoDia::periodo(5 * 60 + 30, *vg) == Periodo::Amanhecer);
  TEST_CHECK(SolDoDia::periodo(9 * 60, *vg) == Periodo::Dia);
  TEST_CHECK(SolDoDia::periodo(17 * 60 + 30, *vg) == Periodo::Entardecer);
  TEST_CHECK(SolDoDia::periodo(19 * 60 + 30, *vg) == Periodo::Noite);
  return 0;
}
