// 18/12/2026: o que a tela Telas manda aplicar depois de cada clique.
#include "shell/norvald/plano_telas.h"
#include "tests/test_check.h"

#include <string>

namespace {

  using namespace norvald::telas;

  Monitor interno() {
    Monitor m{.nome = "eDP-1", .descricao = "Color LCD", .ativo = true, .x = 0, .y = 0, .escala = 2.0};
    m.modos = {{.largura = 2560, .altura = 1600, .hz = 60.0, .atual = true, .preferido = true}};
    return m;
  }

  Monitor externo() {
    Monitor m{.nome = "HDMI-A-2", .descricao = "HDMI", .ativo = true, .x = 1280, .y = 0, .escala = 1.0};
    m.modos = {{.largura = 1920, .altura = 1080, .hz = 60.0, .atual = true, .preferido = true},
               {.largura = 1920, .altura = 1080, .hz = 59.94},
               {.largura = 1280, .altura = 720, .hz = 60.0},
               {.largura = 1280, .altura = 720, .hz = 50.0}};
    return m;
  }

} // namespace

int main() {
  // sem mudança: tudo como está, interno primeiro, sem buraco
  auto p = planejar({externo(), interno()}, {});
  TEST_CHECK(p.size() == 2);
  TEST_CHECK(p[0].nome == "eDP-1" && p[0].x == 0);
  TEST_CHECK(p[1].nome == "HDMI-A-2" && p[1].x == 1280);

  // escala do interno de 2 para 1: ele passa a ocupar 2560 px e o externo anda junto
  Mudanca m1;
  m1.nome = "eDP-1";
  m1.escala = 1.0;
  p = planejar({interno(), externo()}, m1);
  TEST_CHECK(p[0].escala == 1.0);
  TEST_CHECK(p[1].x == 2560);

  // resolução nova sem taxa: pega a maior da resolução
  Mudanca m2;
  m2.nome = "HDMI-A-2";
  m2.resolucao = {1280, 720};
  p = planejar({interno(), externo()}, m2);
  TEST_CHECK(p[1].largura == 1280 && p[1].altura == 720 && p[1].hz == 60.0);

  // taxa que o monitor não tem: cai para a maior
  Mudanca m3;
  m3.nome = "HDMI-A-2";
  m3.hz = 144.0;
  p = planejar({interno(), externo()}, m3);
  TEST_CHECK(p[1].hz == 60.0);
  m3.hz = 59.94;
  p = planejar({interno(), externo()}, m3);
  TEST_CHECK(p[1].hz == 59.94);

  // lado: o externo vai para a esquerda e o interno anda para a direita dele
  Mudanca m4;
  m4.lado = Lado::Esquerda;
  p = planejar({interno(), externo()}, m4);
  TEST_CHECK(p[1].x == 0 && p[0].x == 1920);

  // o lado de hoje se mantém quando ninguém pediu para mudar (externo em cima)
  auto ext = externo();
  ext.x = 0;
  ext.y = -1080;
  p = planejar({interno(), ext}, {});
  TEST_CHECK(p[1].y == 0 && p[0].y == 1080);

  // monitor desligado fica fora
  auto desl = externo();
  desl.ativo = false;
  p = planejar({interno(), desl}, {});
  TEST_CHECK(p.size() == 1);
  TEST_CHECK(planejar({}, {}).empty());

  // perfis: o conjunto e o interno sozinho com a mesma escala
  p = planejar({interno(), externo()}, m1);
  const auto perfis = perfisDoPlano(p, true);
  TEST_CHECK(perfis.size() == 2);
  TEST_CHECK(perfis[0].nome == "norvald_eDP-1_HDMI-A-2");
  TEST_CHECK(perfis[1].nome == "norvald_eDP-1");
  TEST_CHECK(perfis[1].saidas[0].escala == 1.0 && perfis[1].saidas[0].x == 0);
  TEST_CHECK(perfisDoPlano(planejar({interno()}, {}), true).size() == 1);
  return 0;
}
