// O relevo da ilha e do dock (25/12/2026): tecla sobe, apertada afunda, poço é cavado, brilho só no aviso não visto.
#include "shell/norvald/relevo.h"
#include "test_check.h"
#include "ui/palette.h"

namespace r = norvald::relevo;
using norvald::TomDoAviso;

int main() {
  RoundedRectStyle s;
  r::alto()(s);
  TEST_CHECK(s.relief.mode == ReliefMode::Raised);
  TEST_CHECK(s.relief.light.a > 0.0F && s.relief.shadow.a > 0.0F);
  r::fundo(0.5F)(s);
  TEST_CHECK(s.relief.mode == ReliefMode::Sunken);
  TEST_CHECK(s.relief.size == 0.5F);

  r::brilho(TomDoAviso::Zap, true, 13.0F)(s);
  const Color verde = s.relief.glow;
  TEST_CHECK(s.relief.glowBlur == 13.0F && verde.g > verde.r);
  r::brilho(TomDoAviso::Urgente, true, 13.0F)(s);
  TEST_CHECK(s.relief.glow.r > s.relief.glow.g * 2.0F);
  r::brilho(TomDoAviso::Comum, false, 13.0F)(s); // visto: apaga
  TEST_CHECK(s.relief.glowBlur == 0.0F);
  TEST_CHECK(s.relief.mode == ReliefMode::Sunken); // o brilho não mexe no relevo

  // o relevo entra na comparação: sem isso a peça não redesenha ao afundar
  RoundedRectStyle a;
  RoundedRectStyle b;
  r::fundo()(b);
  TEST_CHECK(!(a == b));
  return 0;
}
