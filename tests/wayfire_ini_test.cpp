// 18/12/2026: WayfireIni grava sem estragar o wayfire.ini do Eduardo (comentários, ordem, outras seções).
#include "shell/norvald/wayfire_ini.h"
#include "tests/test_check.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

  std::string conteudo(const std::string& caminho) {
    std::ifstream in(caminho);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
  }

  void escrever(const std::string& caminho, const std::string& texto) {
    std::ofstream(caminho, std::ios::trunc) << texto;
  }

} // namespace

int main() {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "norvald_wayfire_ini_test";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const std::string ini = (dir / "wayfire.ini").string();

  // lê valor existente; chave ou seção ausente dão nullopt; comentário não é chave
  escrever(ini,
           "# meu arquivo\n"
           "[core]\n"
           "plugins = alpha animate\n"
           "\n"
           "[input]\n"
           "xkb_layout = norvald\n"
           "# natural_scroll = false\n"
           "natural_scroll = true\n"
           "tap_to_click=true\n"
           "\n"
           "[autostart]\n"
           "0_env = x\n");
  WayfireIni w(ini);
  TEST_CHECK(w.ler("input", "natural_scroll") == std::optional<std::string>("true"));
  TEST_CHECK(w.ler("input", "tap_to_click") == std::optional<std::string>("true"));
  TEST_CHECK(w.ler("input", "mouse_cursor_speed") == std::nullopt);
  TEST_CHECK(w.ler("expo", "toggle") == std::nullopt);
  // a chave de outra seção não vaza
  TEST_CHECK(w.ler("input", "plugins") == std::nullopt);
  TEST_CHECK(w.ler("core", "plugins") == std::optional<std::string>("alpha animate"));

  // troca valor existente sem mexer no resto
  TEST_CHECK(w.gravar("input", "natural_scroll", "false"));
  TEST_CHECK(w.ler("input", "natural_scroll") == std::optional<std::string>("false"));
  TEST_CHECK(conteudo(ini) ==
             "# meu arquivo\n[core]\nplugins = alpha animate\n\n[input]\nxkb_layout = norvald\n"
             "# natural_scroll = false\nnatural_scroll = false\ntap_to_click=true\n\n[autostart]\n0_env = x\n");

  // chave nova entra no fim da seção, antes da linha em branco que a separa da próxima
  TEST_CHECK(w.gravar("input", "mouse_cursor_speed", "0.4"));
  TEST_CHECK(conteudo(ini) ==
             "# meu arquivo\n[core]\nplugins = alpha animate\n\n[input]\nxkb_layout = norvald\n"
             "# natural_scroll = false\nnatural_scroll = false\ntap_to_click=true\nmouse_cursor_speed = 0.4\n\n"
             "[autostart]\n0_env = x\n");

  // seção que falta é criada no fim; as existentes ficam como estavam
  TEST_CHECK(w.gravar("expo", "duration", "300"));
  TEST_CHECK(w.ler("expo", "duration") == std::optional<std::string>("300"));
  TEST_CHECK(w.ler("input", "mouse_cursor_speed") == std::optional<std::string>("0.4"));
  const std::string depois = conteudo(ini);
  TEST_CHECK(depois.find("[autostart]\n0_env = x\n\n[expo]\nduration = 300\n") != std::string::npos);

  // mesmo valor: arquivo idêntico
  const std::string antes = conteudo(ini);
  TEST_CHECK(w.gravar("expo", "duration", "300"));
  TEST_CHECK(conteudo(ini) == antes);

  // arquivo sem a seção [input] (e sem final de linha) não quebra
  escrever(ini, "[core]\nplugins = alpha");
  TEST_CHECK(w.ler("input", "tap_to_click") == std::nullopt);
  TEST_CHECK(w.gravar("input", "tap_to_click", "false"));
  TEST_CHECK(conteudo(ini) == "[core]\nplugins = alpha\n\n[input]\ntap_to_click = false\n");

  // arquivo que não existe é criado, com a pasta
  WayfireIni novo((dir / "sub" / "novo.ini").string());
  TEST_CHECK(novo.ler("input", "x") == std::nullopt);
  TEST_CHECK(novo.gravar("input", "left_handed_mode", "true"));
  TEST_CHECK(novo.ler("input", "left_handed_mode") == std::optional<std::string>("true"));

  // caminho vazio vira ~/.config/wayfire.ini
  setenv("HOME", "/tmp/casa-teste", 1);
  TEST_CHECK(WayfireIni().caminho() == "/tmp/casa-teste/.config/wayfire.ini");

  fs::remove_all(dir);
  return 0;
}
