// Norvald OS (18/12/2026): a tela Atalhos grava no wayfire.ini de verdade; um atalho trocado não pode apagar
// o dos outros, nem duplicar uma combinação (o Wayfire fica com um dos dois sem funcionar).
#include "core/input/key_modifiers.h"
#include "shell/norvald/atalhos_catalogo.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <xkbcommon/xkbcommon-keysyms.h>

using norvald::AtalhosCatalogo;

namespace {

  std::string arquivoTemporario(const std::string& conteudo) {
    const auto p = std::filesystem::temp_directory_path() / ("norvald_atalhos_test_" + std::to_string(std::rand()) + ".ini");
    std::ofstream(p) << conteudo;
    return p.string();
  }

  const norvald::AtalhoLinha* achar(const std::vector<norvald::AtalhoLinha>& v, const std::string& id) {
    for (const auto& l : v) {
      if (id == l.def->id) return &l;
    }
    return nullptr;
  }

  constexpr const char* kIni = R"([core]
plugins = alpha animate grid command
vwidth = 4

[grid]
slot_l = <super> KEY_LEFT
slot_r = <super> KEY_RIGHT

[vswitch]
binding_left = <ctrl> <alt> KEY_LEFT

[fast-switcher]
activate = <alt> KEY_TAB

[expo]
toggle = <super> KEY_TAB | swipe up 3

[command]
binding_term = <super> KEY_ENTER
command_term = foot
)";

} // namespace

int main() {
  // catálogo: ids únicos e nenhum atalho editável (20/12: tabela Mac só de leitura)
  {
    const auto& t = AtalhosCatalogo::todos();
    for (std::size_t i = 0; i < t.size(); ++i) {
      for (std::size_t j = i + 1; j < t.size(); ++j) {
        TEST_CHECK(std::string(t[i].id) != t[j].id);
      }
      TEST_CHECK(!t[i].editavel);
    }
  }

  const std::string caminho = arquivoTemporario(kIni);
  WayfireIni ini(caminho);
  AtalhosCatalogo cat(ini);

  {
    const auto l = cat.linhas();
    TEST_CHECK(achar(l, "slot_l")->combo == "<super> KEY_LEFT");
    TEST_CHECK(achar(l, "slot_l")->ativo);
    TEST_CHECK(AtalhosCatalogo::rotuloMac(*achar(l, "slot_l")->def) == "Ctrl+Cmd+←");
    TEST_CHECK(achar(l, "alternar")->ativo);
    TEST_CHECK(achar(l, "bloquear")->combo.empty() && !achar(l, "bloquear")->ativo); // não existia no arquivo
    TEST_CHECK(achar(l, "fechar_janela")->ativo);                                    // é do app, nada a conferir
    TEST_CHECK(AtalhosCatalogo::rotuloMac(*achar(l, "rapido")->def) == "Sem atalho");
    // a barra do Wayfire ("A | B") não derruba mais a linha
    TEST_CHECK(achar(l, "expo")->combo == "<super> KEY_TAB" && achar(l, "expo")->ativo);
    TEST_CHECK(!achar(l, "lancador")->ativo); // o ini de teste não tem; o do Eduardo ganha o bloco novo
  }

  // busca: sem acento, por nome, grupo e pela tecla do Mac
  {
    const auto l = cat.linhas();
    TEST_CHECK(AtalhosCatalogo::filtrar(l, "").size() == l.size());
    TEST_CHECK(!AtalhosCatalogo::filtrar(l, "espaco").empty());
    const auto tab = AtalhosCatalogo::filtrar(l, "cmd+tab");
    TEST_CHECK(tab.size() == 1 && std::string(tab[0].def->id) == "alternar");
    TEST_CHECK(AtalhosCatalogo::filtrar(l, "zzzz").empty());
    TEST_CHECK(AtalhosCatalogo::dobrar("Ação MÃO") == "acao mao");
  }

  // todos são só leitura: recusa sem tocar no arquivo
  {
    const auto r = cat.trocar("slot_l", {XKB_KEY_bracketleft, KeyMod::Alt});
    TEST_CHECK(!r.ok);
    TEST_CHECK(ini.ler("grid", "slot_l") == "<super> KEY_LEFT");
    TEST_CHECK(!cat.trocar("nao_existe", {XKB_KEY_a, KeyMod::Alt}).ok);
  }

  // padrões: só preenche o que falta, nunca sobrescreve, e acrescenta o oswitch
  {
    const int n = cat.garantirPadroes();
    TEST_CHECK(n > 0);
    TEST_CHECK(ini.ler("grid", "slot_l") == "<super> KEY_LEFT");
    TEST_CHECK(ini.ler("command", "binding_bloquear") == "<super> KEY_L");
    const auto cmd = ini.ler("command", "command_bloquear");
    TEST_CHECK(cmd.has_value() && cmd->find("session lock") != std::string::npos);
    TEST_CHECK(ini.ler("command", "binding_captura_regiao") == "<super> <shift> KEY_4");
    // 20/12: Cmd+, ficou com os apps (preferências do app, como no Mac); a Central não tem atalho
    TEST_CHECK(!ini.ler("command", "binding_central").has_value());
    TEST_CHECK(ini.ler("wm-actions", "minimize") == "<super> KEY_H");
    TEST_CHECK(ini.ler("oswitch", "next_output_with_win") == "<super> <shift> KEY_RIGHT");
    TEST_CHECK(!ini.ler("command", "binding_rapido").has_value()); // sem tecla no Mac: nada a escrever
    TEST_CHECK(ini.ler("core", "plugins")->find("oswitch") != std::string::npos);
    TEST_CHECK(cat.garantirPadroes() == 0); // segunda vez não escreve nada
    TEST_CHECK(achar(cat.linhas(), "bloquear")->ativo);
  }

  std::filesystem::remove(caminho);
  return 0;
}
