// 18/12/2026: leitura do wlr-randr (Configurações › Telas). O texto abaixo é o do Mac dele com o monitor da HDMI.
#include "shell/norvald/monitores.h"
#include "tests/test_check.h"

#include <string>

int main() {
  using namespace norvald::telas;
  const std::string texto =
      "HDMI-A-2 \"XXX HDMI (HDMI-A-2)\"\n"
      "  Make: XXX\n"
      "  Model: HDMI\n"
      "  Serial: (null)\n"
      "  Physical size: 520x320 mm\n"
      "  Enabled: yes\n"
      "  Modes:\n"
      "    1920x1080 px, 60.000000 Hz (preferred, current)\n"
      "    1920x1080 px, 60.000000 Hz\n"
      "    1920x1080 px, 59.939999 Hz\n"
      "    1280x720 px, 60.000000 Hz\n"
      "    1280x1024 px, 75.025002 Hz\n"
      "  Position: 2560,0\n"
      "  Transform: normal\n"
      "  Scale: 1.000000\n"
      "  Adaptive Sync: disabled\n"
      "eDP-1 \"Apple Computer Inc Color LCD (eDP-1)\"\n"
      "  Make: Apple Computer Inc\n"
      "  Enabled: yes\n"
      "  Modes:\n"
      "    2560x1600 px, 60.000000 Hz (preferred, current)\n"
      "  Position: 0,0\n"
      "  Transform: normal\n"
      "  Scale: 2.000000\n"
      "  Adaptive Sync: disabled\n"
      "DP-1 \"Desligado (DP-1)\"\n"
      "  Enabled: no\n"
      "  Modes:\n"
      "    1024x768 px, 60.000000 Hz\n"
      "  Position: 0,0\n"
      "  Scale: 1.000000\n";
  const auto m = lerWlrRandr(texto);
  TEST_CHECK(m.size() == 3);
  TEST_CHECK(m[0].nome == "HDMI-A-2");
  TEST_CHECK(m[0].descricao == "XXX HDMI");
  TEST_CHECK(!m[0].interno());
  TEST_CHECK(m[0].ativo);
  TEST_CHECK(m[0].x == 2560 && m[0].y == 0);
  // o modo repetido (60 Hz duas vezes) vira um só, e o marcador "current" não se perde
  TEST_CHECK(m[0].modos.size() == 4);
  TEST_CHECK(m[0].modoAtual() != nullptr && m[0].modoAtual()->largura == 1920);
  TEST_CHECK(m[1].interno());
  TEST_CHECK(m[1].escala == 2.0);
  TEST_CHECK(m[1].larguraLogica() == 1280 && m[1].alturaLogica() == 800);
  TEST_CHECK(!m[2].ativo);
  TEST_CHECK(m[2].modoAtual() == nullptr);

  const auto res = resolucoes(m[0]);
  TEST_CHECK(res.size() == 3);
  TEST_CHECK(res[0] == std::make_pair(1920, 1080));
  TEST_CHECK(res[2] == std::make_pair(1280, 720));
  const auto t = taxas(m[0], 1920, 1080);
  TEST_CHECK(t.size() == 2 && t[0] == 60.0);
  TEST_CHECK(maiorTaxa(m[0], 1920, 1080) == 60.0);
  TEST_CHECK(maiorTaxa(m[0], 800, 600) == 0.0);

  TEST_CHECK(rotuloResolucao(1920, 1080) == "1920 × 1080");
  TEST_CHECK(rotuloTaxa(60.0) == "60 Hz");
  TEST_CHECK(rotuloTaxa(59.939999) == "59,94 Hz");
  TEST_CHECK(rotuloEscala(1.25) == "125%");
  TEST_CHECK(lerWlrRandr("").empty());

  // padrão: interna densa 200%; interna comum, externa (mesmo densa) e sem tamanho físico, 100%
  TEST_CHECK(m[0].larguraMm == 520 && m[0].alturaMm == 320);
  TEST_CHECK(m[0].modoPadrao() != nullptr && m[0].modoPadrao()->largura == 1920);
  Monitor tela{.nome = "eDP-1"};
  tela.modos = {{.largura = 2560, .altura = 1600, .hz = 60.0, .preferido = true}};
  TEST_CHECK(escalaPadrao(tela) == 1.0);
  tela.larguraMm = 286;
  TEST_CHECK(escalaPadrao(tela) == 2.0);
  tela.modos.push_back({.largura = 1280, .altura = 800, .hz = 60.0, .atual = true});
  TEST_CHECK(escalaPadrao(tela) == 2.0); // vale a nativa, não a escolhida agora
  tela.larguraMm = 344;
  TEST_CHECK(escalaPadrao(tela) == 1.0); // 189 ppp
  tela.larguraMm = 286;
  tela.nome = "HDMI-A-2";
  TEST_CHECK(escalaPadrao(tela) == 1.0);
  // sem marca de preferido: a maior resolução
  Monitor semMarca{.nome = "DP-1"};
  semMarca.modos = {{.largura = 1280, .altura = 720, .hz = 60.0}, {.largura = 1920, .altura = 1080, .hz = 60.0}};
  TEST_CHECK(semMarca.modoPadrao()->largura == 1920);
  return 0;
}
