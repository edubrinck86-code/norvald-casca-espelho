// 18/12/2026: tela Armazenamento: pastas da conta, tamanhos, formato e a trava da limpeza do cache.
#include "shell/norvald/armazenamento_limpeza.h"
#include "shell/norvald/armazenamento_medidor.h"
#include "shell/norvald/armazenamento_pastas.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

namespace {
  void escrever(const fs::path& p, std::size_t bytes) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << std::string(bytes, 'x');
  }
}

int main() {
  // user-dirs.dirs: pasta com nome em português, $HOME trocado, "desligada" (= $HOME) e chave ausente
  const std::string ud = "# comentário\nXDG_DOWNLOAD_DIR=\"$HOME/Transferências\"\nXDG_DOCUMENTS_DIR=\"$HOME/\"\n";
  TEST_CHECK(ArmazenamentoPastas::lerChave(ud, "DOWNLOAD", "/home/a") == "/home/a/Transferências");
  TEST_CHECK(ArmazenamentoPastas::lerChave(ud, "DOCUMENTS", "/home/a").empty());
  TEST_CHECK(ArmazenamentoPastas::lerChave(ud, "MUSIC", "/home/a").empty());
  TEST_CHECK(ArmazenamentoPastas::lerChave("XDG_DOWNLOAD_DIR=\"relativo\"\n", "DOWNLOAD", "/home/a").empty());

  const auto p = ArmazenamentoPastas::daConta("/home/a", ud, "/dados", "/cache");
  TEST_CHECK(p.downloads == "/home/a/Transferências");
  TEST_CHECK(p.documentos == "/home/a/Documents"); // sem chave válida, cai no padrão
  TEST_CHECK(p.motor == "/dados/norvald");
  TEST_CHECK(p.cache == "/cache");

  // formato: decimal, vírgula, sem casa decimal acima de 100
  TEST_CHECK(ArmazenamentoMedidor::formatar(0) == "0 B");
  TEST_CHECK(ArmazenamentoMedidor::formatar(999) == "999 B");
  TEST_CHECK(ArmazenamentoMedidor::formatar(12'000) == "12 KB");
  TEST_CHECK(ArmazenamentoMedidor::formatar(1'400'000'000ULL) == "1,4 GB");
  TEST_CHECK(ArmazenamentoMedidor::formatar(820'000'000ULL) == "820 MB");

  // tamanho: soma o que está dentro, ignora o que não existe, não segue link simbólico para fora
  const fs::path raiz = fs::temp_directory_path() / ("arm_test_" + std::to_string(::getpid()));
  fs::remove_all(raiz);
  escrever(raiz / "cache/a/um.bin", 100'000);
  escrever(raiz / "cache/dois.bin", 50'000);
  escrever(raiz / "fora/grande.bin", 5'000'000);
  fs::create_symlink(raiz / "fora", raiz / "cache/link");
  const auto t = ArmazenamentoMedidor::tamanho((raiz / "cache").string());
  TEST_CHECK(t >= 150'000);
  TEST_CHECK(t < 1'000'000); // o link para "fora" (5 MB) não entrou
  TEST_CHECK(ArmazenamentoMedidor::tamanho((raiz / "naoexiste").string()) == 0);

  const auto d = ArmazenamentoMedidor::usoDoDisco(raiz.string());
  TEST_CHECK(d.total > 0);
  TEST_CHECK(d.usado() <= d.total);
  TEST_CHECK(d.fracaoUsada() >= 0.0 && d.fracaoUsada() <= 1.0);
  TEST_CHECK(ArmazenamentoMedidor::usoDoDisco("/caminho/que/nao/existe").total == 0);

  // trava: nunca apaga o HOME, a raiz ou caminho curto/relativo/com ".."
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("/", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("/home", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("/home/a", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("/home/a/", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura(".cache", "/home/a"));
  TEST_CHECK(!ArmazenamentoLimpeza::pastaSegura("/home/a/../..", "/home/a"));
  TEST_CHECK(ArmazenamentoLimpeza::pastaSegura("/home/a/.cache", "/home/a"));
  TEST_CHECK(ArmazenamentoLimpeza::limpar("/home", "/home/a") == 0);

  // limpar: esvazia o cache, preserva as pastas da casca, não toca no alvo do link
  escrever(raiz / "cache/norvald/vivo.db", 10'000);
  escrever(raiz / "cache/Codex/sessao.json", 5'000);
  // o padrão não apaga o que não conhece (Codex fica)
  ArmazenamentoLimpeza::limpar((raiz / "cache").string(), "/home/inexistente");
  TEST_CHECK(fs::exists(raiz / "cache/Codex/sessao.json"));
  // o número do aviso é o que a limpeza apaga: só os itens da lista, não a pasta inteira (20/12/2026)
  const auto previsto = ArmazenamentoLimpeza::medirApagavel((raiz / "cache").string(), "/home/inexistente",
                                                            {"a", "dois*", "link"});
  TEST_CHECK(previsto >= 150'000);
  TEST_CHECK(previsto < ArmazenamentoMedidor::tamanho((raiz / "cache").string()));
  TEST_CHECK(ArmazenamentoLimpeza::medirApagavel("/home", "/home/a") == 0);
  const auto liberado =
      ArmazenamentoLimpeza::limpar((raiz / "cache").string(), "/home/inexistente", {"a", "dois*", "link"});
  TEST_CHECK(liberado >= 150'000);
  TEST_CHECK(liberado == previsto); // aviso e efeito batem
  TEST_CHECK(fs::exists(raiz / "cache")); // a pasta fica, só o conteúdo sai
  TEST_CHECK(!fs::exists(raiz / "cache/a"));
  TEST_CHECK(!fs::exists(raiz / "cache/dois.bin"));
  TEST_CHECK(!fs::is_symlink(raiz / "cache/link"));
  TEST_CHECK(fs::exists(raiz / "cache/norvald/vivo.db"));
  TEST_CHECK(fs::exists(raiz / "cache/Codex/sessao.json"));
  TEST_CHECK(fs::exists(raiz / "fora/grande.bin"));

  fs::remove_all(raiz);
  return 0;
}
