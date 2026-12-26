// 22/12/2026: a análise da olhada rápida em markdown (dialeto do nv-md, marcação do Pango e o teto de leitura).
#include "shell/norvald/markdown_leitura.h"
#include "shell/norvald/markdown_trechos.h"
#include "tests/test_check.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

using nv::md::BlockType;
namespace fs = std::filesystem;

int main() {
  const norvald::MarkdownTrechos t{.destaque = "#111111", .grifo = "#222222", .codigo = "#333333", .mono = "monospace"};
  const auto doc = nv::md::parse("---\ntipo: exemplo\n---\n"
                                 "# Título\n\n"
                                 "Um **forte**, *leve*, `a<b` e ==marcado== com [[Outra nota]] & [site](https://exemplo.test).\n\n"
                                 "- [x] feita\n- [ ] aberta\n\n"
                                 "> [!dica]\n> Guarde.\n\n"
                                 "> citado\n\n"
                                 "| a | b |\n|---|--:|\n| 1 | 2 |\n\n"
                                 "```sh\nls\n```\n\n---\n");
  const auto& b = doc.root.children;
  TEST_CHECK(b.size() == 8);
  TEST_CHECK(b[0].type == BlockType::Heading && b[0].level == 1);
  TEST_CHECK(b[2].type == BlockType::BulletList && b[2].children.size() == 2);
  TEST_CHECK(b[2].children[0].task == nv::md::Task::Done);
  TEST_CHECK(b[2].children[1].task == nv::md::Task::Open);
  TEST_CHECK(b[3].type == BlockType::Callout && b[3].callout == nv::md::Callout::Dica);
  TEST_CHECK(b[4].type == BlockType::Quote);
  TEST_CHECK(b[5].type == BlockType::Table && b[5].children.size() == 2);
  TEST_CHECK(b[5].children[0].children[0].header);
  TEST_CHECK(b[6].type == BlockType::CodeBlock && b[6].literal == "ls\n");
  TEST_CHECK(b[7].type == BlockType::Rule);

  const std::string m = t.marcacao(b[1].runs);
  const auto tem = [&m](const char* s) { return m.find(s) != std::string::npos; };
  TEST_CHECK(tem("<b>forte</b>"));
  TEST_CHECK(tem("<i>leve</i>"));
  TEST_CHECK(tem("a&lt;b"));
  TEST_CHECK(tem("background=\"#222222\" background_alpha=\"30%\">marcado</span>"));
  TEST_CHECK(tem("foreground=\"#111111\">Outra nota</span>"));
  TEST_CHECK(tem(" &amp; "));
  TEST_CHECK(tem("underline=\"single\">site</span>"));
  TEST_CHECK(!tem("==") && !tem("[["));

  TEST_CHECK(norvald::MarkdownLeitura::ehMarkdown("a/LEIA.MD"));
  TEST_CHECK(!norvald::MarkdownLeitura::ehMarkdown("a/leia.txt"));

  const fs::path dir = fs::temp_directory_path() / ("norvald-md-" + std::to_string(getpid()));
  fs::create_directories(dir);
  const fs::path grande = dir / "grande.md";
  {
    std::ofstream f(grande);
    for (int i = 0; i < 400; ++i) f << "linha com acentuação\n";
  }
  const auto corte = norvald::MarkdownLeitura::de(grande, 1000);
  TEST_CHECK(corte.cortado && corte.texto.size() <= 1000 && corte.texto.back() == '\n');
  // uma linha só, maior que o teto: não parte o caractere acentuado
  const fs::path linha = dir / "linha.md";
  std::ofstream(linha) << "a" << std::string("ééééééééé");
  const auto curto = norvald::MarkdownLeitura::de(linha, 4);
  TEST_CHECK(curto.cortado && curto.texto == "aé");
  const auto inteiro = norvald::MarkdownLeitura::de(linha);
  TEST_CHECK(!inteiro.cortado && inteiro.texto.size() == 19);
  TEST_CHECK(norvald::MarkdownLeitura::de(dir / "nao-existe.md").texto.empty());
  fs::remove_all(dir);
  return 0;
}
