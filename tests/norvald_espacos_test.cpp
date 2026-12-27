// Norvald, espaços da ilha: o número da placa e o lugar de cada janela na miniatura.
#include "shell/norvald/ilha_espacos.h"
#include "tests/test_check.h"

#include <cmath>

using namespace norvald::ilha;

namespace {
  bool perto(float a, float b) { return std::fabs(a - b) < 0.001F; }
} // namespace

int main() {
  TEST_CHECK(romano(1) == "I" && romano(4) == "IV" && romano(9) == "IX" && romano(14) == "XIV");
  TEST_CHECK(romano(0).empty() && romano(40).empty());

  // a segunda tela começa em 1920: a conta é a partir do canto dela
  const Retangulo tela{.x = 1920.0F, .y = 0.0F, .largura = 1920.0F, .altura = 1080.0F};
  const auto meia = lugarNaTela({.x = 1920.0F, .y = 0.0F, .largura = 960.0F, .altura = 1080.0F}, tela);
  TEST_CHECK(perto(meia.x, 0.0F) && perto(meia.largura, 0.5F) && perto(meia.altura, 1.0F));

  // com um pedaço para fora ainda aparece; inteira para fora, ou sem tamanho conhecido, não
  const auto borda = lugarNaTela({.x = 1820.0F, .y = 540.0F, .largura = 200.0F, .altura = 200.0F}, tela);
  TEST_CHECK(borda.x < 0.0F && perto(borda.y, 0.5F) && borda.largura > 0.0F);
  TEST_CHECK(lugarNaTela({.x = 0.0F, .y = 0.0F, .largura = 900.0F, .altura = 900.0F}, tela) == LugarDaJanela{});
  TEST_CHECK(lugarNaTela({.x = 1920.0F, .y = 0.0F}, tela) == LugarDaJanela{});
  TEST_CHECK(lugarNaTela({.x = 0.0F, .y = 0.0F, .largura = 9.0F, .altura = 9.0F}, {}) == LugarDaJanela{});
  return 0;
}
