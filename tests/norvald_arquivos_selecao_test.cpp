// 22/12/2026: seleção de vários no Arquivos (Cmd+clique, Shift+clique, laço).
#include "shell/norvald/arquivos_selecao.h"
#include "tests/test_check.h"

using norvald::ArquivosSelecao;
using Conjunto = std::set<int>;

int main() {
  ArquivosSelecao s;
  TEST_CHECK(s == -1 && s.quantos() == 0);
  s = 3;
  TEST_CHECK(s.foco() == 3 && s.marcados() == Conjunto{3} && !s.varios());

  s.alternar(5);
  TEST_CHECK(s.marcados() == Conjunto{3, 5} && s.foco() == 5 && s.varios());
  s.alternar(5); // de novo tira, e o foco volta para quem ficou
  TEST_CHECK(s.marcados() == Conjunto{3} && s.foco() == 3);
  s.alternar(3);
  TEST_CHECK(s.quantos() == 0 && s.foco() == -1);

  s = 2;
  s.ate(5);
  TEST_CHECK(s.marcados() == Conjunto{2, 3, 4, 5} && s.foco() == 5);
  s.ate(0); // a âncora não anda
  TEST_CHECK(s.marcados() == Conjunto{0, 1, 2});

  s.tudo(4);
  TEST_CHECK(s.quantos() == 4);
  s.caber(2);
  TEST_CHECK(s.marcados() == Conjunto{0, 1} && s.foco() < 2);
  s.tudo(0);
  TEST_CHECK(s.foco() == -1 && s.quantos() == 0);

  s.marcar({7, 9});
  TEST_CHECK(s.foco() == 7 && s.varios());
  TEST_CHECK(ArquivosSelecao::inverter({1, 2}, {2, 3}) == Conjunto{1, 3});
  s = -1;
  TEST_CHECK(s.quantos() == 0);
}
