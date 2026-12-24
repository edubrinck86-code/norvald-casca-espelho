// 15/12/2026: o papel que muda com a hora e a cor de destaque tirada dele (Configurações › Papel de parede).
#include "shell/norvald/papel_do_dia.h"
#include "theme/palette_transform.h"
#include "tests/test_check.h"

int main() {
  using norvald::Periodo;
  // períodos do protótipo: amanhecer 5–8, dia 8–17, entardecer 17–19, noite
  TEST_CHECK(norvald::periodoDaHora(4) == Periodo::Noite);
  TEST_CHECK(norvald::periodoDaHora(5) == Periodo::Amanhecer);
  TEST_CHECK(norvald::periodoDaHora(8) == Periodo::Dia);
  TEST_CHECK(norvald::periodoDaHora(16) == Periodo::Dia);
  TEST_CHECK(norvald::periodoDaHora(17) == Periodo::Entardecer);
  TEST_CHECK(norvald::periodoDaHora(19) == Periodo::Noite);
  TEST_CHECK(norvald::periodoDaHora(23) == Periodo::Noite);

  // variações iguais às da função variacoes() do protótipo para #a2dd88 (floresta), calculadas no navegador
  const auto v = norvald::variacoesDaCor(0xa2dd88);
  TEST_CHECK(norvald::hexDe(v[0].first) == "#a2dd88");
  TEST_CHECK(norvald::hexDe(v[0].second) == "#d4efc7");
  TEST_CHECK(norvald::hexDe(v[1].first) == "#aebfa6");
  TEST_CHECK(norvald::hexDe(v[2].second) == "#d1f6c1");
  TEST_CHECK(norvald::hexDe(v[3].first) == "#88dd9c");
  TEST_CHECK(norvald::hexDe(0xbdd394) == "#bdd394");

  // 21/12/2026, contrato mudou de propósito (UX v4): a 1ª cor fixa é o cobre #c8834f (antes o musgo #bdd394) e é o
  // padrão do tema; "Do papel" continua como opção (variação 0..3). O musgo sai da lista.
  TEST_CHECK(norvald::coresFixas()[0] == 0xc8834f);
  TEST_CHECK(norvald::hexDe(norvald::coresFixas()[0]) == "#c8834f");
  TEST_CHECK(norvald::kCobreTema == 0xc8834f);
  TEST_CHECK(norvald::kVariacaoFixa < 0);
  for (const std::uint32_t c : norvald::coresFixas()) {
    TEST_CHECK(c != 0xbdd394);
  }

  // destaque: troca primary e secondary; hex inválido não mexe em nada
  noctalia::theme::TokenMap t{{"primary", 0xFF000000U}, {"secondary", 0xFF000000U}, {"surface", 0xFF0E1613U}};
  TEST_CHECK(noctalia::theme::applyAccent(t, "#c0795c,#e0b09c"));
  TEST_CHECK(t["primary"] == 0xFFC0795CU);
  TEST_CHECK(t["secondary"] == 0xFFE0B09CU);
  TEST_CHECK(t["surface"] == 0xFF0E1613U);
  TEST_CHECK(noctalia::theme::applyAccent(t, " #8fb0d9 "));
  TEST_CHECK(t["primary"] == 0xFF8FB0D9U);
  TEST_CHECK(!noctalia::theme::applyAccent(t, "azul"));
  TEST_CHECK(t["primary"] == 0xFF8FB0D9U);
  return 0;
}
