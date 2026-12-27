// Norvald, prateleira: o que foi guardado, o que chegou por último e o endereço que os apps recebem ao colar um arquivo.
#include "shell/norvald/downloads_lista.h"
#include "shell/norvald/prateleira_lista.h"
#include "tests/test_check.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

int main() {
  const fs::path tmp = fs::temp_directory_path() / ("norvald-prateleira-" + std::to_string(::getpid()));
  fs::create_directories(tmp / "docs");
  fs::create_directories(tmp / "fotos/Capturas de tela");
  fs::create_directories(tmp / ".config");
  ::setenv("HOME", tmp.c_str(), 1);
  ::setenv("NOCTALIA_STATE_HOME", (tmp / "estado").c_str(), 1);
  const auto arq = [&](const char* nome, const char* dentro = "x") {
    const fs::path p = tmp / nome;
    std::ofstream(p) << dentro;
    return p;
  };

  // guardados: ordem de chegada, sem repetir, e na pasta de estado da casca que está rodando
  TEST_CHECK(PrateleiraLista::ler().empty());
  TEST_CHECK(PrateleiraLista::guardar("/a.pdf") && PrateleiraLista::guardar("/b.txt") && !PrateleiraLista::guardar("/a.pdf"));
  TEST_CHECK((PrateleiraLista::ler() == std::vector<std::string>{"/a.pdf", "/b.txt"}));
  TEST_CHECK(fs::exists(tmp / "estado/noctalia/prateleira.json"));
  PrateleiraLista::tirar("/a.pdf");
  TEST_CHECK((PrateleiraLista::ler() == std::vector<std::string>{"/b.txt"}));
  std::ofstream(tmp / "estado/noctalia/prateleira.json") << "{ quebrado";
  TEST_CHECK(PrateleiraLista::ler().empty()); // arquivo estragado não derruba a barra

  // chegou por último: o que ainda baixa vem primeiro e o nome reservado pelo navegador não aparece em dobro
  arq("docs/pronto.pdf");
  arq("docs/grande.iso", "");
  arq("docs/grande.iso.crdownload");
  arq("docs/.escondido");
  arq("fotos/praia.jpg"); // de Imagens só entram as capturas
  arq("fotos/Capturas de tela/Captura de tela.png");
  const auto itens = itensRecentes(tmp / "docs", tmp / "fotos", 10);
  TEST_CHECK(itens.size() == 3);
  TEST_CHECK(itens[0].baixando && itens[0].nome == "grande.iso");
  TEST_CHECK(itensRecentes(tmp / "docs", tmp / "fotos", 2).size() == 2);
  TEST_CHECK(itensRecentes(tmp / "nao-existe", tmp / "nem-esta", 10).empty());

  const auto agora = std::chrono::system_clock::now();
  TEST_CHECK(haQuanto(agora, agora) == "agora");
  TEST_CHECK(haQuanto(agora - std::chrono::minutes(3), agora) == "há 3 min");
  TEST_CHECK(tamanhoCurto(12'000'000) == "12 MB" && tamanhoCurto(1'500'000'000) == "1,5 GB");

  // a pasta que o sistema registrou vale mais que o nome de costume
  TEST_CHECK(pastaDaConta("XDG_DOWNLOAD_DIR", "Downloads") == tmp / "Downloads");
  std::ofstream(tmp / ".config/user-dirs.dirs") << "XDG_DOWNLOAD_DIR=\"$HOME/Baixados\"\n";
  TEST_CHECK(pastaDaConta("XDG_DOWNLOAD_DIR", "Downloads") == tmp / "Baixados");

  TEST_CHECK(tipoDoArquivo("/x/nota.pdf") == "PDF" && tipoDoArquivo("/x/sem-tipo") == "ARQ");
  TEST_CHECK(enderecoDoArquivo("/a b/ação#1.pdf") == "file:///a%20b/a%C3%A7%C3%A3o%231.pdf");

  std::error_code erro;
  fs::remove_all(tmp, erro);
  return 0;
}
