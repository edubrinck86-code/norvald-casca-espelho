// 21/12/2026 (U1, UX v4): cor do espaço no aro e relógio do nome sob a ilha.
#include "shell/norvald/aro_espaco.h"
#include "shell/norvald/espaco_aviso.h"
#include "tests/test_check.h"

int main() {
  using namespace norvald;

  TEST_CHECK(corPadraoDoEspaco("Exemplo") == 0xc8834f);
  TEST_CHECK(corPadraoDoEspaco("TESE") == 0x8aa6c9);
  TEST_CHECK(corPadraoDoEspaco("financeiro") == 0xdca774);
  TEST_CHECK(corPadraoDoEspaco("Huginn") == 0xc0795c);
  TEST_CHECK(corPadraoDoEspaco("Qualquer coisa") == kCobreEspaco);
  TEST_CHECK(corPadraoDoEspaco("") == kCobreEspaco);

  AroEspaco aro;
  int avisos = 0;
  std::string ultimo;
  aro.aoTrocar([&](const std::string& n, std::uint32_t) {
    ++avisos;
    ultimo = n;
  });
  TEST_CHECK(aro.corAtual() == kCobreEspaco);
  TEST_CHECK(!aro.trocar("1", "Tese")); // início da casca não é troca
  TEST_CHECK(aro.corAtual() == 0x8aa6c9);
  TEST_CHECK(avisos == 0);
  TEST_CHECK(!aro.trocar("1", "Tese")); // mesma área: nada
  TEST_CHECK(aro.trocar("2", "Huginn"));
  TEST_CHECK(avisos == 1 && ultimo == "Huginn" && aro.corAtual() == 0xc0795c);
  TEST_CHECK(aro.trocar("3", "Área 3")); // sem nome conhecido: cobre
  TEST_CHECK(aro.corAtual() == kCobreEspaco && aro.nomeAtual() == "Área 3");

  aro.definirCor("Área 3", 0x112233); // cor escolhida pela pessoa vale na hora, sem avisar
  TEST_CHECK(aro.corAtual() == 0x112233 && avisos == 2);
  aro.definirCor("Área 3", 0);
  TEST_CHECK(aro.corAtual() == kCobreEspaco);

  EspacoAviso a;
  TEST_CHECK(!a.visivel(0) && a.opacidade(0) == 0.0F);
  a.mostrar("Exemplo", 0xc8834f, 1000);
  TEST_CHECK(a.visivel(1000) && a.visivel(2299) && !a.visivel(2300) && !a.visivel(999));
  TEST_CHECK(a.opacidade(1000) == 0.0F);
  TEST_CHECK(a.opacidade(1000 + EspacoAviso::kEntradaMs) == 1.0F);
  TEST_CHECK(a.opacidade(1600) == 1.0F);
  TEST_NEAR(a.opacidade(2200), 0.5F, 0.01F);
  TEST_CHECK(a.opacidade(2300) == 0.0F);
  TEST_CHECK(a.nome() == "Exemplo" && a.cor() == 0xc8834f);
  return 0;
}
