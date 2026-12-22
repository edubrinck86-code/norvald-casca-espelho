#include "shell/lockscreen/lockscreen_chuva.h"
#include "tests/test_check.h"

#include <algorithm>
#include <cmath>

using lockscreen::ChuvaVidro;

int main() {
  // Sem área não há chuva.
  ChuvaVidro vazia;
  vazia.avancar(1.0F);
  TEST_CHECK(vazia.gotas().empty());

  // Teto de 140 gotas, mesmo depois de muito tempo.
  ChuvaVidro chuva;
  chuva.definirArea(1280.0F, 800.0F);
  for (int i = 0; i < 4000; ++i) {
    chuva.avancar(1.0F / 30.0F);
    TEST_CHECK(static_cast<int>(chuva.gotas().size()) <= ChuvaVidro::kMaxGotas);
  }
  TEST_CHECK(chuva.gotas().size() > 20); // e o vidro não fica seco

  // Dentro da área horizontal (com folga da deriva), raios e velocidades válidos, rastro nunca negativo.
  for (const auto& gota : chuva.gotas()) {
    TEST_CHECK(gota.x > -40.0F && gota.x < 1280.0F + 40.0F);
    TEST_CHECK(gota.raio >= 1.0F && gota.raio <= 3.5F);
    TEST_CHECK(gota.velocidade > 0.0F);
    TEST_CHECK(ChuvaVidro::comprimentoRastro(gota) >= 0.0F);
    TEST_CHECK(gota.cauda <= gota.y + 0.001F);
  }

  // Uma gota só: nasce acima da tela, desce, e depois que cai o rastro se apaga e ela sai da lista.
  ChuvaVidro uma(7U, 1);
  uma.definirArea(200.0F, 100.0F);
  uma.avancar(0.3F); // 4/s * 0,1 s (dt cortado em 0,1) ainda não gera a primeira
  for (int i = 0; i < 20 && uma.gotas().empty(); ++i) {
    uma.avancar(0.1F);
  }
  TEST_CHECK(uma.gotas().size() == 1);
  float yAnterior = uma.gotas()[0].y;
  bool desceu = false;
  bool caiu = false;
  for (int i = 0; i < 3000 && !uma.gotas().empty(); ++i) {
    uma.avancar(0.05F);
    if (uma.gotas().empty()) {
      break;
    }
    const auto& gota = uma.gotas()[0];
    TEST_CHECK(gota.y >= yAnterior - 0.0001F); // nunca sobe
    desceu = desceu || gota.y > yAnterior;
    yAnterior = gota.y;
    caiu = caiu || gota.caiu;
    if (gota.caiu) {
      TEST_CHECK(ChuvaVidro::comprimentoRastro(gota) >= 1.0F); // só fica na lista enquanto ainda há rastro
    }
  }
  TEST_CHECK(desceu);
  TEST_CHECK(caiu);
  // Com um teto de uma gota, quando a primeira some a lista tem de poder receber outra: o vidro não trava.
  TEST_CHECK(uma.gotas().size() <= 1);

  // Mesma semente, mesma chuva.
  ChuvaVidro a(42U);
  ChuvaVidro b(42U);
  a.definirArea(640.0F, 480.0F);
  b.definirArea(640.0F, 480.0F);
  for (int i = 0; i < 300; ++i) {
    a.avancar(0.033F);
    b.avancar(0.033F);
  }
  TEST_CHECK(a.gotas().size() == b.gotas().size());
  for (std::size_t i = 0; i < a.gotas().size(); ++i) {
    TEST_CHECK(a.gotas()[i].x == b.gotas()[i].x);
    TEST_CHECK(a.gotas()[i].y == b.gotas()[i].y);
  }

  // dt gigante (máquina suspensa) é cortado: nenhuma gota salta para fora de uma vez.
  ChuvaVidro salto;
  salto.definirArea(800.0F, 600.0F);
  salto.preaquecer(5.0F);
  const auto antes = salto.gotas().size();
  salto.avancar(3600.0F);
  TEST_CHECK(salto.gotas().size() + 2 >= antes);

  // preaquecer enche o vidro; reiniciar esvazia; mudar a área recomeça; a mesma área não mexe.
  ChuvaVidro cheia;
  cheia.definirArea(800.0F, 600.0F);
  cheia.preaquecer(12.0F);
  TEST_CHECK(cheia.gotas().size() >= 20);
  const auto n = cheia.gotas().size();
  cheia.definirArea(800.0F, 600.0F);
  TEST_CHECK(cheia.gotas().size() == n);
  cheia.definirArea(1024.0F, 768.0F);
  TEST_CHECK(cheia.gotas().empty());
  cheia.preaquecer(12.0F);
  cheia.reiniciar();
  TEST_CHECK(cheia.gotas().empty());

  // maxGotas fora da faixa é limitado ao teto.
  ChuvaVidro enorme(1U, 100000);
  enorme.definirArea(500.0F, 500.0F);
  enorme.preaquecer(200.0F);
  TEST_CHECK(static_cast<int>(enorme.gotas().size()) <= ChuvaVidro::kMaxGotas);
  return 0;
}
