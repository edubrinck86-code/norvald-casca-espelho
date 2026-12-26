// 21/12/2026 (UX v4, U9): as curvas e os tempos dos efeitos do painel rápido, lançador, grade e avisos.
// Referência: prototipo-noctalia-v4.html (--ease .22,1,.36,1; --mola .34,1.56,.64,1; cascata 40 ms; contador 600 ms).
#include "shell/norvald/efeito_curvas.h"
#include "tests/test_check.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
  bool perto(float a, float b, float tol) { return std::abs(a - b) <= tol; }
}

int main() {
  namespace ef = norvald::efeito;

  // pontas fixas das duas curvas
  TEST_CHECK(perto(ef::entradaForte(0.0F), 0.0F, 1e-4F));
  TEST_CHECK(perto(ef::entradaForte(1.0F), 1.0F, 1e-4F));
  TEST_CHECK(perto(ef::mola(0.0F), 0.0F, 1e-4F));
  TEST_CHECK(perto(ef::mola(1.0F), 1.0F, 1e-4F));

  // a saída forte nunca passa de 1 e anda sempre para a frente
  float anterior = 0.0F;
  for (int i = 1; i <= 100; ++i) {
    const float v = ef::entradaForte(static_cast<float>(i) / 100.0F);
    TEST_CHECK(v >= anterior - 1e-5F);
    TEST_CHECK(v <= 1.0F + 1e-4F);
    anterior = v;
  }
  // forte: com 20% do tempo já passou da metade (o CSS dá ~0,6)
  TEST_CHECK(ef::entradaForte(0.2F) > 0.5F);

  // a mola da ilha: Leve passa pouco (2% a 5%), o painel cheio quase nada; as duas terminam em 1 sem degrau
  for (const auto& [zeta, minimo, teto] : {std::array{ef::kZetaLeve, 1.02F, 1.05F}, std::array{ef::kZetaPainel, 1.0F, 1.01F}}) {
    float pico = 0.0F;
    for (int i = 0; i <= 200; ++i) {
      pico = std::max(pico, ef::molaDaIlha(static_cast<float>(i) / 200.0F, zeta));
    }
    TEST_CHECK(pico >= minimo && pico <= teto);
    TEST_CHECK(perto(ef::molaDaIlha(0.0F, zeta), 0.0F, 1e-6F));
    TEST_CHECK(perto(ef::molaDaIlha(1.0F, zeta), 1.0F, 1e-6F));
    TEST_CHECK(perto(ef::molaDaIlha(0.999F, zeta), 1.0F, 5e-3F));
  }

  // a mola passa de 1 (a bolinha estica) e assenta em 1
  float maximo = 0.0F;
  for (int i = 0; i <= 100; ++i) {
    maximo = std::max(maximo, ef::mola(static_cast<float>(i) / 100.0F));
  }
  TEST_CHECK(maximo > 1.05F);
  TEST_CHECK(maximo < 1.30F);

  // cascata: 0, 40, 80, 120 e o atraso para de crescer no 4º bloco
  TEST_CHECK(perto(ef::atrasoCascata(0), 0.0F, 1e-4F));
  TEST_CHECK(perto(ef::atrasoCascata(1), 40.0F, 1e-4F));
  TEST_CHECK(perto(ef::atrasoCascata(2), 80.0F, 1e-4F));
  TEST_CHECK(perto(ef::atrasoCascata(3), 120.0F, 1e-4F));
  TEST_CHECK(perto(ef::atrasoCascata(9), 120.0F, 1e-4F));
  TEST_CHECK(perto(ef::atrasoCascata(-2), 0.0F, 1e-4F));

  // o bloco só começa depois do atraso e termina em 1 depois de atraso + duração
  TEST_CHECK(perto(ef::progressoCascata(30.0F, 1), 0.0F, 1e-4F));
  TEST_CHECK(ef::progressoCascata(80.0F, 1) > 0.0F);
  TEST_CHECK(perto(ef::progressoCascata(40.0F + ef::kCascataDuracaoMs, 1), 1.0F, 1e-4F));
  TEST_CHECK(perto(ef::progressoCascata(5000.0F, 7), 1.0F, 1e-4F));

  // a duração total cobre o último bloco: 4 blocos = 120 + 240; 1 bloco = 240; nenhum = só a duração base
  TEST_CHECK(perto(ef::duracaoCascata(4), 360.0F, 1e-4F));
  TEST_CHECK(perto(ef::duracaoCascata(1), 240.0F, 1e-4F));
  TEST_CHECK(perto(ef::duracaoCascata(20), 360.0F, 1e-4F));
  TEST_CHECK(perto(ef::duracaoCascata(0), 240.0F, 1e-4F));

  // contador: começa em 0, chega ao alvo em 600 ms, nunca passa dele e só sobe
  TEST_CHECK(ef::valorContador(0.0F, 86) == 0);
  TEST_CHECK(ef::valorContador(ef::kContadorMs, 86) == 86);
  TEST_CHECK(ef::valorContador(99999.0F, 86) == 86);
  int ultimo = 0;
  for (int ms = 0; ms <= 700; ms += 10) {
    const int v = ef::valorContador(static_cast<float>(ms), 86);
    TEST_CHECK(v >= ultimo);
    TEST_CHECK(v <= 86);
    ultimo = v;
  }
  TEST_CHECK(ef::valorContador(300.0F, 86) > 43); // saída forte: na metade do tempo já passou da metade
  TEST_CHECK(ef::valorContador(100.0F, 0) == 0);  // sem bateria, nada sobe
  TEST_CHECK(ef::valorContador(100.0F, -5) == 0);

  return 0;
}
