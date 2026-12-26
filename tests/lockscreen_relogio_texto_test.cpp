#include "shell/lockscreen/lockscreen_relogio_texto.h"
#include "tests/test_check.h"

#include <chrono>
#include <ctime>
#include <string>

using namespace lockscreen::relogio_texto;

int main() {
  std::tm tm{};
  tm.tm_hour = 7;
  tm.tm_min = 5;
  TEST_CHECK(hora(tm) == "07:05");
  tm.tm_hour = 23;
  tm.tm_min = 59;
  TEST_CHECK(hora(tm) == "23:59");

  // 21/12/2026 é segunda-feira (tm_wday = 1).
  tm.tm_wday = 1;
  tm.tm_mday = 21;
  tm.tm_mon = 11;
  TEST_CHECK(dataExtensa(tm) == "segunda-feira, 21 de dezembro");
  tm.tm_wday = 0;
  tm.tm_mday = 3;
  tm.tm_mon = 2;
  TEST_CHECK(dataExtensa(tm) == "domingo, 3 de março");
  tm.tm_wday = 6;
  tm.tm_mon = 0;
  TEST_CHECK(dataExtensa(tm) == "sábado, 3 de janeiro");

  // Valores fora da faixa não estouram o vetor.
  tm.tm_wday = 9;
  tm.tm_mon = 14;
  TEST_CHECK(!dataExtensa(tm).empty());

  // Falta até o próximo minuto fechar, com 0,5 s de folga.
  TEST_CHECK(ateProximoMinuto(120) == std::chrono::milliseconds(60500));
  TEST_CHECK(ateProximoMinuto(119) == std::chrono::milliseconds(1500));
  TEST_CHECK(ateProximoMinuto(150) == std::chrono::milliseconds(30500));

  TEST_CHECK(std::string(kFrase) == "A lealdade se mede pelo que se recusa.");
  return 0;
}
