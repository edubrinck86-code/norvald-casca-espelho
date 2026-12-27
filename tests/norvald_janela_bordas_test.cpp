// Norvald OS (21/12/2026): qual borda o ponteiro pegou; um erro aqui redimensiona pelo lado errado ou rouba o clique.
#include "shell/norvald/janela_bordas.h"
#include "tests/test_check.h"
#include "wayland/cursor_de_tema.h"

#include <string_view>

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
  // sem cursor-shape-v1 (Wayfire 0.9) a casca desenha o cursor pelo nome: cada borda precisa do seu, e a volta é a seta
  for (const std::uint32_t borda : {1U, 2U, 4U, 8U, 5U, 9U, 6U, 10U}) {
    const std::string_view nome = CursorDeTema::nomes(BordasDaJanela::cursorDa(borda)).front();
    TEST_CHECK(nome.ends_with("-resize"));
  }
  TEST_CHECK(std::string_view(CursorDeTema::nomes(BordasDaJanela::cursorDa(0)).front()) == "default");
  TEST_CHECK(std::string_view(CursorDeTema::nomes(9999).front()) == "default");
  // duplo clique na barra: rápido e no mesmo lugar; o primeiro aperto nunca conta como segundo
  TEST_CHECK(BordasDaJanela::duploClique(1000, 1250, 1.0F, 2.0F));
  TEST_CHECK(!BordasDaJanela::duploClique(1000, 1401, 0.0F, 0.0F));
  TEST_CHECK(!BordasDaJanela::duploClique(1000, 1200, 7.0F, 0.0F));
  TEST_CHECK(!BordasDaJanela::duploClique(0, 100, 0.0F, 0.0F));
  TEST_CHECK(BordasDaJanela::duploClique(4294967200U, 50U, 0.0F, 0.0F)); // o relógio de 32 bits deu a volta
  return 0;
}
