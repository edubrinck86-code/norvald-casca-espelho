// 24/12/2026: poucas miniaturas por vez, a mais nova na frente; a que falhou não volta.
#include "shell/norvald/miniaturas_fila.h"
#include "tests/test_check.h"

using norvald::MiniaturasFila;

int main() {
  MiniaturasFila f(2);
  int avisos = 0;
  const auto avisar = [&avisos] { ++avisos; };
  for (const char* id : {"a", "b", "c", "d"}) f.pedir(id, avisar);
  f.pedir("a", avisar); // voltou à vista: passa na frente, sem duplicar
  TEST_CHECK(f.esperando() == 4);
  TEST_CHECK(f.proximo() == "a");
  TEST_CHECK(f.proximo() == "d");
  TEST_CHECK(!f.proximo().has_value()); // duas por vez

  f.pedir("a", avisar); // rodando: só soma o aviso
  TEST_CHECK(f.esperando() == 2);
  for (const auto& a : f.terminou("a", true)) a();
  TEST_CHECK(avisos == 3);
  TEST_CHECK(f.proximo() == "c");

  TEST_CHECK(f.terminou("d", false).empty()); // falhou: ninguém redesenha
  f.pedir("d", avisar);
  TEST_CHECK(f.esperando() == 1);
  TEST_CHECK(f.proximo() == "b");
  TEST_CHECK(!f.proximo().has_value());
  return 0;
}
