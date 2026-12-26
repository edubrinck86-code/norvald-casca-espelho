// 24/12/2026: quais apps escondidos devolvem memória, e quais nunca.
#include "shell/norvald/apps_esquecidos_logica.h"
#include "tests/test_check.h"

using L = norvald::AppsEsquecidosLogica;
using Pids = std::vector<int>;
using namespace std::chrono_literals;

int main() {
  // uma janela à vista vale pelo app todo; pid inválido some
  const auto apps = L::porApp({{.pid = 10}, {.pid = 10, .aVista = true}, {.pid = 20}, {.pid = 20, .poupado = true}, {.pid = 0}});
  TEST_CHECK(apps.size() == 2 && apps[0].aVista && apps[1].poupado);

  L l;
  const std::vector<L::Observado> escondido{{.pid = 10}, {.pid = 20, .poupado = true}, {.pid = 30, .aVista = true}};
  TEST_CHECK(l.vencidos(escondido, 0s).empty());
  TEST_CHECK(l.vencidos(escondido, 14min).empty());
  TEST_CHECK(l.vencidos(escondido, 15min) == Pids{10});
  TEST_CHECK(l.vencidos(escondido, 16min) == Pids{10}); // ainda não cedeu: continua na lista
  l.cedeu(10);
  TEST_CHECK(l.vencidos(escondido, 60min).empty()); // uma vez por sumiço
  TEST_CHECK(l.vencidos({{.pid = 10, .aVista = true}}, 61min).empty());
  TEST_CHECK(l.vencidos(escondido, 62min).empty()); // voltou e sumiu: conta do zero
  TEST_CHECK(l.vencidos(escondido, 77min) == Pids{10});

  TEST_CHECK(L::poupar("chrome-hnpfjngllnobngcgfapefoaidbinmjnm-Default") && !L::poupar("com.anthropic.Claude"));
  TEST_CHECK(L::apertado(34, 100) && !L::apertado(35, 100) && !L::apertado(-1, 100) && !L::apertado(1, 0));

  TEST_CHECK(L::grupoDeApp("/user.slice/user-1000.slice/user@1000.service/app.slice/run-p1-i2.scope"));
  TEST_CHECK(!L::grupoDeApp("/user.slice/user-1000.slice/session-3.scope"));
  TEST_CHECK(!L::grupoDeApp("/user.slice/user-1000.slice/user@1000.service/app.slice/norvald-motor.service"));
  TEST_CHECK(!L::grupoDeApp("/x/app.slice/../y.scope") && !L::grupoDeApp(""));
  return 0;
}
