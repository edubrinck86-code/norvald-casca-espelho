#include "shell/norvald/microfone_em_uso.h"
#include "tests/test_check.h"

using norvald::FluxoCaptura;

int main() {
  // sem fluxo nenhum: indicador some
  TEST_CHECK(!norvald::microfoneEmUso({}));
  TEST_CHECK(norvald::dicaMicrofone({}).empty());

  // um fluxo de microfone ativo: aparece
  TEST_CHECK(norvald::microfoneEmUso({{.app = "Chrome"}}));
  TEST_CHECK(norvald::dicaMicrofone({{.app = "Chrome"}}) == "Microfone em uso por Chrome");

  // câmera e tela não acendem o indicador do microfone
  TEST_CHECK(!norvald::microfoneEmUso({{.app = "Zoom", .ehMicrofone = false}}));

  // fluxo sem nome (interno do grafo) não conta
  TEST_CHECK(!norvald::microfoneEmUso({{.app = ""}}));

  // repetidos viram um só, em ordem
  const auto apps = norvald::appsGravandoMicrofone({{.app = "Foot"}, {.app = "Chrome"}, {.app = "Foot"}});
  TEST_CHECK(apps.size() == 2 && apps[0] == "Chrome" && apps[1] == "Foot");
  TEST_CHECK(norvald::dicaMicrofone({{.app = "Foot"}, {.app = "Chrome"}}) == "Microfone em uso por Chrome, Foot");

  // mistura: só o fluxo de microfone decide
  TEST_CHECK(norvald::microfoneEmUso({{.app = "Zoom", .ehMicrofone = false}, {.app = "Chrome"}}));
  return 0;
}
