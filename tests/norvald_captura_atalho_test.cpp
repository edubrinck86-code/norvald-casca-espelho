// 18/12/2026: a tecla de captura no wayfire.ini (Configurações › Captura).
#include "shell/norvald/captura_atalho.h"
#include "shell/norvald/wayfire_ini.h"
#include "tests/test_check.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

int main() {
  using namespace norvald::captura;

  TEST_CHECK(comandoDoModo(Modo::Janela) == "sh -c '$HOME/.local/bin/noctalia msg screenshot-window'");
  TEST_CHECK(modoDoComando(comandoDoModo(Modo::Regiao)) == Modo::Regiao);
  TEST_CHECK(modoDoComando(comandoDoModo(Modo::TelaInteira)) == Modo::TelaInteira);
  TEST_CHECK(!modoDoComando("foot").has_value());

  TEST_CHECK(mesmoCombo("<super> <shift> KEY_4", "<shift> <super> key_4"));
  TEST_CHECK(!mesmoCombo("KEY_PRINT", "<super> KEY_PRINT"));
  TEST_CHECK(teclasOferecidas().size() == 1 && teclasOferecidas().front().combo == "KEY_PRINT");

  const auto caminho = (std::filesystem::temp_directory_path() / "norvald_captura_atalho_test.ini").string();
  {
    std::ofstream f(caminho, std::ios::trunc);
    f << "[input]\ntap_to_click = true\n\n[command]\nbinding_term = <super> KEY_ENTER\ncommand_term = foot\n";
  }
  WayfireIni ini(caminho);

  // sem nada gravado: modo padrão e nenhuma tecla
  Atalho a = lerAtalho(ini);
  TEST_CHECK(a.modo == Modo::Regiao && a.combo.empty());

  a.modo = Modo::Janela;
  a.combo = "KEY_PRINT";
  TEST_CHECK(gravarAtalho(ini, a));
  const Atalho b = lerAtalho(WayfireIni(caminho));
  TEST_CHECK(b.modo == Modo::Janela && b.combo == "KEY_PRINT");

  // o resto do arquivo não muda
  std::stringstream ss;
  ss << std::ifstream(caminho).rdbuf();
  const std::string texto = ss.str();
  TEST_CHECK(texto.find("tap_to_click = true") != std::string::npos);
  TEST_CHECK(texto.find("command_term = foot") != std::string::npos);

  a.combo = "<super> <shift> KEY_4";
  TEST_CHECK(gravarAtalho(ini, a));
  TEST_CHECK(lerAtalho(ini).combo == "<super> <shift> KEY_4");

  std::remove(caminho.c_str());
  return 0;
}
