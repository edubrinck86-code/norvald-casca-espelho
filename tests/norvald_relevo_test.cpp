// Norvald, relevo da ilha e do dock: tecla sobe, poço é cavado, e só quem nasce dentro do Escopo sai esculpido.
#include "tests/test_check.h"
#include "ui/norvald_relevo.h"

namespace r = norvald::relevo;

int main() {
  RoundedRectStyle s;
  r::subir(s);
  TEST_CHECK(s.relief.mode == ReliefMode::Raised);
  TEST_CHECK(s.relief.light.a > 0.0F && s.relief.shadow.a > 0.0F);
  r::afundar(s, 0.5F);
  TEST_CHECK(s.relief.mode == ReliefMode::Sunken && s.relief.size == 0.5F);

  // o relevo entra na comparação: sem isso a peça não redesenha ao afundar
  const RoundedRectStyle a;
  RoundedRectStyle b;
  r::afundar(b);
  TEST_CHECK(!(a == b));

  // Configurações, menus e Luciole ficam de fora; escopos encaixados não apagam o de fora
  TEST_CHECK(!r::ativo());
  {
    const r::Escopo fora;
    TEST_CHECK(r::ativo());
    { const r::Escopo dentro; }
    TEST_CHECK(r::ativo());
  }
  TEST_CHECK(!r::ativo());
  return 0;
}
