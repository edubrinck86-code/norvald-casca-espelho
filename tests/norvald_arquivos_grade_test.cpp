// 24/12/2026: onde cada item do Arquivos fica e quais existem perto da vista (a pasta de 3.000 parava a tela).
#include "shell/norvald/arquivos_grade.h"
#include "tests/test_check.h"

using norvald::ArquivosGrade;
using Conjunto = std::set<int>;

int main() {
  // grade de 100×50 com vão 10 em 430 de largura: cabem 4 (4×100 + 3×10 = 430)
  const ArquivosGrade g(10, 430.0F, 100.0F, 50.0F, 10.0F);
  TEST_CHECK(g.colunas() == 4);
  TEST_CHECK(ArquivosGrade(10, 429.0F, 100.0F, 50.0F, 10.0F).colunas() == 3);
  TEST_CHECK(ArquivosGrade(10, 5.0F, 100.0F, 50.0F, 10.0F).colunas() == 1);
  TEST_CHECK(g.alturaTotal() == 170.0F); // 3 linhas, sem vão no fim
  TEST_CHECK(g.item(5).x == 110.0F && g.item(5).y == 60.0F);

  TEST_CHECK((g.entre(0.0F, 50.0F) == ArquivosGrade::Faixa{0, 4}));
  TEST_CHECK((g.entre(-500.0F, 61.0F) == ArquivosGrade::Faixa{0, 8}));
  TEST_CHECK((g.entre(120.0F, 9000.0F) == ArquivosGrade::Faixa{8, 10})); // última linha incompleta
  TEST_CHECK((g.entre(500.0F, 600.0F) == ArquivosGrade::Faixa{}));
  TEST_CHECK((g.entre(-90.0F, -10.0F) == ArquivosGrade::Faixa{}));

  // laço, inclusive no vão entre os itens
  TEST_CHECK((g.tocados(90.0F, 40.0F, 120.0F, 70.0F) == Conjunto{0, 1, 4, 5}));
  TEST_CHECK(g.tocados(101.0F, 0.0F, 109.0F, 50.0F).empty());
  TEST_CHECK(g.tocados(300.0F, 125.0F, 430.0F, 170.0F).empty()); // depois do último item

  // lista: largura toda, sem vão
  const ArquivosGrade l(3000, 600.0F, 0.0F, 34.0F, 8.0F);
  TEST_CHECK(l.colunas() == 1 && l.alturaTotal() == 102000.0F && l.item(2).y == 68.0F && l.item(2).largura == 600.0F);
  TEST_CHECK((l.entre(3400.0F, 4080.0F) == ArquivosGrade::Faixa{100, 120}));

  // toda ficha aparece em alguma vista e a vista nunca traz a pasta toda
  int vistos = 0;
  for (float y = 0.0F; y < l.alturaTotal(); y += 340.0F) {
    const auto f = l.entre(y, y + 340.0F);
    TEST_CHECK(f.inicio == vistos && f.fim - f.inicio <= 10);
    vistos = f.fim;
  }
  TEST_CHECK(vistos == 3000);

  const ArquivosGrade vazia(0, 600.0F, 100.0F, 34.0F, 8.0F);
  TEST_CHECK(vazia.alturaTotal() == 0.0F && (vazia.entre(0.0F, 100.0F) == ArquivosGrade::Faixa{}));
  return 0;
}
