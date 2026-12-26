// Relógios de fuso e barra de amplitude da ficha do clima: horário de verão de Nova York e virada do dia em Tóquio.
#include "shell/norvald/amplitude_clima.h"
#include "shell/norvald/fuso_logica.h"
#include "tests/test_check.h"

#include <chrono>

int main() {
  using namespace std::chrono;
  using norvald::lerFuso;
  const auto& sp = *locate_zone("America/Sao_Paulo");
  const auto& londres = norvald::kCidadesPadrao[1];
  const auto& ny = norvald::kCidadesPadrao[2];
  const auto& toquio = norvald::kCidadesPadrao[3];
  const auto utc = [](year_month_day d, int h, int m) { return system_clock::time_point(sys_days(d) + hours(h) + minutes(m)); };

  // verão de Nova York começa em 08/03/2026 às 07:00 UTC: 01:59 salta para 03:00
  const auto antes = lerFuso(ny, sp, utc(2026y / 3 / 8, 6, 59));
  const auto depois = lerFuso(ny, sp, utc(2026y / 3 / 8, 7, 0));
  TEST_CHECK(antes && depois);
  TEST_CHECK(norvald::textoHora(*antes) == "01:59" && antes->diferencaMin == -120);
  TEST_CHECK(norvald::textoHora(*depois) == "03:00" && depois->diferencaMin == -60);
  TEST_CHECK(norvald::textoRelacao(*depois) == "−1 h");

  // Tóquio vira o dia quando em São Paulo ainda é meio-dia
  const auto vespera = lerFuso(toquio, sp, utc(2026y / 12 / 21, 14, 59));
  const auto virou = lerFuso(toquio, sp, utc(2026y / 12 / 21, 15, 0));
  TEST_CHECK(vespera && virou);
  TEST_CHECK(vespera->dias == 0 && vespera->hora == 23);
  TEST_CHECK(virou->dias == 1 && virou->hora == 0 && !virou->dia);
  TEST_CHECK(norvald::textoRelacao(*virou) == "+12 h · amanhã");

  // de Tóquio olhando Nova York: ontem
  const auto ontem = lerFuso(ny, *locate_zone("Asia/Tokyo"), utc(2026y / 12 / 21, 16, 0));
  TEST_CHECK(ontem && ontem->dias == -1);

  const auto meioDia = lerFuso(londres, sp, utc(2026y / 12 / 21, 12, 0));
  TEST_CHECK(meioDia && meioDia->dia);
  TEST_CHECK(norvald::textoRelacao(*lerFuso(londres, *locate_zone("Europe/London"), utc(2026y / 12 / 21, 12, 0))) == "mesma hora");
  TEST_CHECK(norvald::textoRelacao(*lerFuso(londres, *locate_zone("Asia/Kolkata"), utc(2026y / 12 / 21, 12, 0))) == "−5 h 30");

  TEST_CHECK(norvald::posicaoNaSemana(10, 10, 30) == 0.0F);
  TEST_CHECK(norvald::posicaoNaSemana(20, 10, 30) == 0.5F);
  TEST_CHECK(norvald::posicaoNaSemana(40, 10, 30) == 1.0F);
  TEST_CHECK(norvald::posicaoNaSemana(5, 20, 20) == 0.5F);
  const auto t = norvald::trechoNaSemana(15, 25, 10, 30);
  TEST_CHECK(t.inicio == 0.25F && t.fim == 0.75F);
  return 0;
}
