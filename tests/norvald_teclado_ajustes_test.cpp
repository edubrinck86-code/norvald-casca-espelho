// Norvald OS (18/12/2026): "Restaurar teclado" volta ao layout próprio do Norvald e à repetição padrão sem mexer
// no resto da seção [input] (o toque do touchpad e o scroll natural são de outras telas).
#include "shell/norvald/teclado_ajustes.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <string>

using norvald::TecladoAjustes;

namespace {
  std::string temporario(const std::string& sufixo, const std::string& conteudo) {
    const auto p = std::filesystem::temp_directory_path() / ("norvald_teclado_test_" + std::to_string(std::rand()) + sufixo);
    std::ofstream(p) << conteudo;
    return p.string();
  }
} // namespace

int main() {
  TEST_CHECK(TecladoAjustes::nomeDoLayout("norvald") == "Norvald GB Mac");
  TEST_CHECK(TecladoAjustes::nomeDoLayout("br") == "Português (Brasil)");
  TEST_CHECK(TecladoAjustes::nomeDoLayout("xx") == "xx");

  const std::string ini = temporario(".ini", "[input]\nxkb_layout = us\nkb_repeat_delay = 900\nxkb_options = caps:escape\nnatural_scroll = true\n");
  WayfireIni w(ini);
  TecladoAjustes t(w);
  TEST_CHECK(t.layoutAtual() == "us");
  TEST_CHECK(t.restaurar());
  TEST_CHECK(t.layoutAtual() == "norvald");
  TEST_CHECK(w.ler("input", "kb_repeat_delay") == "400");
  TEST_CHECK(w.ler("input", "kb_repeat_rate") == "40");
  TEST_CHECK(w.ler("input", "xkb_options").value_or("x").empty());
  TEST_CHECK(w.ler("input", "natural_scroll") == "true");
  std::filesystem::remove(ini);

  // sem a chave, o padrão do Wayfire é "us"
  const std::string vazio = temporario(".ini", "[core]\nvwidth = 4\n");
  WayfireIni w2(vazio);
  TEST_CHECK(TecladoAjustes(w2).layoutAtual() == "us");
  std::filesystem::remove(vazio);

  // keyd: lê as linhas conhecidas; sem arquivo, cai no padrão do Wayfire
  const std::string keyd = temporario(".conf", "[main]\nleftmeta = layer(cmd)\nleftalt=layer(opt)\n");
  TEST_CHECK(TecladoAjustes::descricaoCommand(keyd).find("atalhos de sempre") != std::string::npos);
  TEST_CHECK(TecladoAjustes::descricaoOption(keyd).find("acentos") != std::string::npos);
  TEST_CHECK(TecladoAjustes::descricaoCommand("/nao/existe") == "Tecla Super do sistema");
  TEST_CHECK(TecladoAjustes::descricaoOption("/nao/existe") == "Tecla Alt do sistema");
  std::filesystem::remove(keyd);
  return 0;
}
