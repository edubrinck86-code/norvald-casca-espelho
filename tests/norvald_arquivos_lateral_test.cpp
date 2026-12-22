// 21/12/2026: árvore da lateral e Favoritos da pessoa (pedido dele: navegação como no Windows e reordenar).
#include "shell/norvald/arquivos_arvore.h"
#include "shell/norvald/arquivos_favoritos.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

int main() {
  const fs::path raiz = fs::temp_directory_path() / ("norvald-lateral-" + std::to_string(::getpid()));
  fs::remove_all(raiz);
  fs::create_directories(raiz / "b/fundo");
  fs::create_directories(raiz / "A");
  fs::create_directories(raiz / ".oculta");
  std::ofstream(raiz / "solto.txt") << "x";

  // subpastas: só pastas, sem ocultas, por nome sem caixa
  auto subs = ArquivosArvore::subpastas(raiz);
  TEST_CHECK(subs.size() == 2);
  TEST_CHECK(subs[0].filename() == "A" && subs[1].filename() == "b");
  TEST_CHECK(ArquivosArvore::subpastas(raiz, true).size() == 3);
  TEST_CHECK(ArquivosArvore::subpastas(raiz, false, 1).size() == 1);
  TEST_CHECK(ArquivosArvore::subpastas(raiz / "nao-existe").empty());

  // seta só em quem tem filho
  TEST_CHECK(ArquivosArvore::temSubpastas(raiz));
  TEST_CHECK(ArquivosArvore::temSubpastas(raiz / "b"));
  TEST_CHECK(!ArquivosArvore::temSubpastas(raiz / "A"));
  TEST_CHECK(!ArquivosArvore::temSubpastas(raiz / "b/fundo"));

  // caminho até a pasta aberta: da raiz ao pai do alvo
  auto c = ArquivosArvore::caminhoAte(raiz, raiz / "b/fundo");
  TEST_CHECK(c.size() == 2 && c[0] == raiz && c[1] == raiz / "b");
  TEST_CHECK(ArquivosArvore::caminhoAte(raiz, raiz / "A").size() == 1);
  TEST_CHECK(ArquivosArvore::caminhoAte(raiz, raiz).empty());
  TEST_CHECK(ArquivosArvore::caminhoAte(raiz / "b", raiz / "A").empty());       // fora da raiz
  TEST_CHECK(ArquivosArvore::caminhoAte(raiz / "b/", raiz / "b/fundo").size() == 1); // barra no fim não atrapalha
  TEST_CHECK(ArquivosArvore::caminhoAte("/home/ed", "/home/eduardo/x").empty());     // prefixo de texto não é pai

  // Favoritos: padrão, fixar, desafixar, mover, salvar e reler
  const fs::path arq = raiz / "cfg/favoritos.json";
  {
    ArquivosFavoritos f(arq);
    f.carregar({"/p/um", "/p/dois", "/p/tres", "/p/um"});
    TEST_CHECK(f.pastas().size() == 3); // repetido do padrão não entra duas vezes
    TEST_CHECK(!f.fixar("/p/dois"));   // já estava
    TEST_CHECK(!f.fixar("/p/dois/"));  // barra no fim é a mesma pasta
    TEST_CHECK(f.fixar("/p/quatro"));
    TEST_CHECK(f.pastas().back() == "/p/quatro");
    TEST_CHECK(f.fixar("/p/zero", 0));
    TEST_CHECK(f.pastas().front() == "/p/zero");
    TEST_CHECK(f.mover(0, 4)); // zero vai para o fim
    TEST_CHECK(f.pastas().back() == "/p/zero" && f.pastas().front() == "/p/um");
    TEST_CHECK(f.mover(4, 1));
    TEST_CHECK(f.pastas()[1] == "/p/zero");
    TEST_CHECK(!f.mover(2, 2));
    TEST_CHECK(!f.mover(9, 0));
    TEST_CHECK(f.desafixar("/p/tres"));
    TEST_CHECK(!f.desafixar("/p/tres"));
    TEST_CHECK(f.posicao("/p/quatro") == 3U);
  }
  {
    ArquivosFavoritos f(arq);
    f.carregar({"/outro"}); // o salvo vence o padrão
    TEST_CHECK(f.pastas().size() == 4);
    TEST_CHECK(f.pastas()[0] == "/p/um" && f.pastas()[1] == "/p/zero" && f.pastas()[3] == "/p/quatro");
    TEST_CHECK(!f.contem("/outro"));
  }
  {
    // desafixar tudo fica vazio de propósito, não volta ao padrão
    ArquivosFavoritos f(arq);
    f.carregar({});
    for (auto p : std::vector<fs::path>(f.pastas())) (void)f.desafixar(p);
    ArquivosFavoritos g(arq);
    g.carregar({"/padrao"});
    TEST_CHECK(g.pastas().empty());
  }
  {
    // arquivo estragado: usa o padrão
    std::ofstream(arq, std::ios::trunc) << "{não é json";
    ArquivosFavoritos f(arq);
    f.carregar({"/padrao"});
    TEST_CHECK(f.pastas().size() == 1 && f.pastas()[0] == "/padrao");
  }

  fs::remove_all(raiz);
  return 0;
}
