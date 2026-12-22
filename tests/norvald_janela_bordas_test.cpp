// Norvald OS (21/12/2026): qual borda o ponteiro pegou; um erro aqui redimensiona pelo lado errado ou rouba o clique.
#include "shell/norvald/janela_bordas.h"
#include "tests/test_check.h"

using norvald::BordasDaJanela;

int main() {
  const auto em = [](float x, float y) { return BordasDaJanela::bordaEm(x, y, 800.0F, 600.0F, 6.0F, 14.0F); };
  // valores de xdg_toplevel_resize_edge
  TEST_CHECK(em(400, 0) == 1);
  TEST_CHECK(em(400, 599) == 2);
  TEST_CHECK(em(0, 300) == 4);
  TEST_CHECK(em(799, 300) == 8);
  TEST_CHECK(em(0, 0) == 5);
  TEST_CHECK(em(799, 0) == 9);
  TEST_CHECK(em(0, 599) == 6);
  TEST_CHECK(em(799, 599) == 10);
  // o canto é maior que a faixa
  TEST_CHECK(em(13, 13) == 5);
  TEST_CHECK(em(786, 586) == 10);
  // logo depois da faixa e do canto: é conteúdo
  TEST_CHECK(em(6, 300) == 0);
  TEST_CHECK(em(793, 300) == 0);
  TEST_CHECK(em(400, 6) == 0);
  TEST_CHECK(em(10, 20) == 0);
  TEST_CHECK(em(400, 300) == 0);
  // fora da janela
  TEST_CHECK(em(-1, 300) == 0);
  TEST_CHECK(em(400, 600) == 0);
  return 0;
}
