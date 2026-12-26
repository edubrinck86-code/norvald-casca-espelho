// 18/12/2026: texto e posição dos perfis do kanshi (Configurações › Telas).
#include "shell/norvald/perfis_kanshi.h"
#include "tests/test_check.h"

#include <string>

int main() {
  using namespace norvald::telas;

  SaidaKanshi interna{.nome = "eDP-1", .escala = 2.0, .largura = 2560, .altura = 1600, .hz = 60.0, .x = 0, .y = 0};
  TEST_CHECK(linhaSaida(interna) == "output eDP-1 enable mode 2560x1600@60Hz position 0,0 scale 2");
  SaidaKanshi ext{.nome = "HDMI-A-2", .escala = 1.25, .largura = 1920, .altura = 1080, .hz = 59.94, .x = 1280, .y = 0};
  TEST_CHECK(linhaSaida(ext) == "output HDMI-A-2 enable mode 1920x1080@59.94Hz position 1280,0 scale 1.25");
  SaidaKanshi off{.nome = "DP-1", .ativa = false};
  TEST_CHECK(linhaSaida(off) == "output DP-1 disable");
  SaidaKanshi comEspaco{.nome = "Marca Modelo 1", .escala = 1.0};
  TEST_CHECK(linhaSaida(comEspaco) == "output \"Marca Modelo 1\" enable position 0,0 scale 1");

  const std::string perfil = textoPerfil({.nome = "teste", .saidas = {interna}, .exec = {"echo oi"}});
  TEST_CHECK(perfil == "profile teste {\n  output eDP-1 enable mode 2560x1600@60Hz position 0,0 scale 2\n  exec echo oi\n}\n");

  // disposição: interno 1280x800 lógico e externo 1920x1080
  const auto d = disposicao(1280, 800, {{1920, 1080}}, Lado::Direita);
  TEST_CHECK(d.size() == 2);
  TEST_CHECK(d[0].x == 0 && d[0].y == 0);
  TEST_CHECK(d[1].x == 1280 && d[1].y == 0);
  const auto e = disposicao(1280, 800, {{1920, 1080}}, Lado::Esquerda);
  TEST_CHECK(e[1].x == 0 && e[0].x == 1920);
  const auto a = disposicao(1280, 800, {{1920, 1080}}, Lado::Acima);
  TEST_CHECK(a[1].y == 0 && a[0].y == 1080 && a[0].x == 0);
  const auto b = disposicao(1280, 800, {{1920, 1080}, {800, 600}}, Lado::Abaixo);
  TEST_CHECK(b[1].y == 800 && b[2].y == 1880);

  TEST_CHECK(ladoAtual({0, 0, 1280, 800}, {1280, 0, 1920, 1080}) == Lado::Direita);
  TEST_CHECK(ladoAtual({1920, 0, 1280, 800}, {0, 0, 1920, 1080}) == Lado::Esquerda);
  TEST_CHECK(ladoAtual({0, 1080, 1280, 800}, {0, 0, 1920, 1080}) == Lado::Acima);
  TEST_CHECK(ladoAtual({0, 0, 1280, 800}, {0, 800, 1920, 1080}) == Lado::Abaixo);

  const auto args = argsWlrRandr({interna, ext, off});
  const std::vector<std::string> esperado{"wlr-randr", "--output", "eDP-1", "--on", "--mode", "2560x1600@60Hz", "--pos",
                                          "0,0", "--scale", "2", "--output", "HDMI-A-2", "--on", "--mode",
                                          "1920x1080@59.94Hz", "--pos", "1280,0", "--scale", "1.25", "--output",
                                          "DP-1", "--off"};
  TEST_CHECK(args == esperado);

  // o arquivo real dele (13/12): a troca do conjunto {eDP-1, HDMI-A-1} não pode apagar o resto nem os comentários
  const std::string arquivo =
      "# telas como estão no GNOME hoje\n"
      "profile sozinho {\n"
      "  output eDP-1 enable scale 2\n"
      "}\n"
      "profile com-externa {\n"
      "  output eDP-1 enable scale 2 position 0,0\n"
      "  output HDMI-A-1 enable scale 1 position 1280,0\n"
      "}\n";
  TEST_CHECK(saidasDoBloco("profile x {\n  output eDP-1 enable\n  output \"A B\" disable\n}\n").size() == 2);

  // o mesmo conjunto troca; o outro perfil fica
  PerfilKanshi novoSozinho{.nome = "norvald_eDP-1", .saidas = {{.nome = "eDP-1", .escala = 1.5}}};
  const std::string r1 = substituirPerfil(arquivo, novoSozinho);
  TEST_CHECK(r1.find("# telas como estão no GNOME hoje") != std::string::npos);
  TEST_CHECK(r1.find("profile sozinho") == std::string::npos);
  TEST_CHECK(r1.find("profile com-externa") != std::string::npos);
  TEST_CHECK(r1.find("scale 1.5") != std::string::npos);
  TEST_CHECK(r1.find("profile norvald_eDP-1 {") != std::string::npos);

  // conjunto novo (outra porta): os perfis antigos ficam, o novo entra no fim
  PerfilKanshi outraPorta{.nome = "norvald_eDP-1_HDMI-A-2", .saidas = {{.nome = "eDP-1"}, {.nome = "HDMI-A-2"}}};
  const std::string r2 = substituirPerfil(arquivo, outraPorta);
  TEST_CHECK(r2.find("profile sozinho") != std::string::npos);
  TEST_CHECK(r2.find("profile com-externa") != std::string::npos);
  TEST_CHECK(r2.rfind("profile norvald_eDP-1_HDMI-A-2") > r2.rfind("profile com-externa"));

  // regravar duas vezes não duplica
  const std::string r3 = substituirPerfil(r2, outraPorta);
  TEST_CHECK(r3 == r2);

  // arquivo vazio
  TEST_CHECK(substituirPerfil("", novoSozinho) == textoPerfil(novoSozinho));
  return 0;
}
