// 20/12/2026 (F9): lixeira freedesktop e renomear, sempre em diretório temporário (nunca na lixeira de verdade).
#include "shell/norvald/arquivos_lixeira.h"
#include "shell/norvald/arquivos_renomear.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

namespace {
  void escrever(const fs::path& p, const std::string& txt) {
    fs::create_directories(p.parent_path());
    std::ofstream(p) << txt;
  }
  std::string ler(const fs::path& p) {
    std::ifstream in(p);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  }
}

int main() {
  const fs::path tmp = fs::temp_directory_path() / ("norvald-lixeira-" + std::to_string(::getpid()));
  fs::remove_all(tmp);
  const fs::path lixo = tmp / "Trash";
  const fs::path docs = tmp / "docs";
  ArquivosLixeira lx(lixo);

  // percent-encoding: ida e volta, com espaço, acento e %
  TEST_CHECK(ArquivosLixeira::codificar("/a b/ç%.txt") == "/a%20b/%C3%A7%25.txt");
  TEST_CHECK(ArquivosLixeira::decodificar("/a%20b/%C3%A7%25.txt") == "/a b/ç%.txt");

  // enviar: arquivo vai para files/, .trashinfo no formato da spec, origem sai do lugar
  escrever(docs / "relatório final.txt", "um");
  auto r = lx.enviar(docs / "relatório final.txt");
  TEST_CHECK(r.ok && r.nome == "relatório final.txt");
  TEST_CHECK(!fs::exists(docs / "relatório final.txt"));
  TEST_CHECK(ler(lixo / "files" / "relatório final.txt") == "um");
  const std::string info = ler(lixo / "info" / "relatório final.txt.trashinfo");
  TEST_CHECK(info.starts_with("[Trash Info]\nPath="));
  TEST_CHECK(info.find("Path=" + ArquivosLixeira::codificar((docs / "relatório final.txt").string())) != std::string::npos);
  TEST_CHECK(info.find("DeletionDate=20") != std::string::npos);

  // mesmo nome de novo: não sobrescreve, ganha sufixo
  escrever(docs / "relatório final.txt", "dois");
  r = lx.enviar(docs / "relatório final.txt");
  TEST_CHECK(r.ok && r.nome == "relatório final.txt.2");
  TEST_CHECK(ler(lixo / "files" / "relatório final.txt") == "um");

  // pasta com conteúdo
  escrever(docs / "pasta" / "dentro" / "x.md", "x");
  r = lx.enviar(docs / "pasta");
  TEST_CHECK(r.ok && fs::exists(lixo / "files" / "pasta" / "dentro" / "x.md"));

  // recusas: inexistente, o que já está na lixeira, pasta que contém a lixeira
  TEST_CHECK(!lx.enviar(docs / "nada").ok);
  TEST_CHECK(!lx.enviar(lixo / "files" / "pasta").ok);
  TEST_CHECK(!lx.enviar(tmp).ok);
  TEST_CHECK(fs::exists(lixo / "files" / "pasta"));

  // symlink quebrado também vai (não segue o link)
  fs::create_symlink(tmp / "sumiu", docs / "elo");
  TEST_CHECK(lx.enviar(docs / "elo").ok);
  TEST_CHECK(fs::is_symlink(lixo / "files" / "elo"));

  // listar: origem decodificada, pasta marcada
  auto lista = lx.listar();
  TEST_CHECK(lista.size() == 4);
  bool achouPasta = false;
  for (const auto& e : lista) {
    if (e.nome == "pasta") {
      achouPasta = e.pasta && e.origem == docs / "pasta";
    }
  }
  TEST_CHECK(achouPasta);

  // restaurar: volta ao lugar; se já existe algo lá, vai ao lado e NÃO sobrescreve
  r = lx.restaurar("pasta");
  TEST_CHECK(r.ok && fs::exists(docs / "pasta" / "dentro" / "x.md"));
  TEST_CHECK(!fs::exists(lixo / "info" / "pasta.trashinfo"));
  escrever(docs / "relatório final.txt", "ocupado");
  r = lx.restaurar("relatório final.txt");
  TEST_CHECK(r.ok && r.nome == (docs / "relatório final (restaurado).txt").string());
  TEST_CHECK(ler(docs / "relatório final.txt") == "ocupado");
  TEST_CHECK(ler(docs / "relatório final (restaurado).txt") == "um");

  // restaurar recria a pasta de origem que sumiu
  escrever(docs / "sub" / "a.txt", "a");
  TEST_CHECK(lx.enviar(docs / "sub" / "a.txt").ok);
  fs::remove_all(docs / "sub");
  TEST_CHECK(lx.restaurar("a.txt").ok && ler(docs / "sub" / "a.txt") == "a");

  // nomes com caminho não escapam de files/
  escrever(tmp / "fora.txt", "fora");
  TEST_CHECK(!lx.restaurar("../../fora.txt").ok);
  TEST_CHECK(!lx.apagarDefinitivo("../fora.txt").ok);
  TEST_CHECK(!lx.apagarDefinitivo("..").ok);
  TEST_CHECK(fs::exists(tmp / "fora.txt"));

  // sem .trashinfo, não adivinha o destino
  escrever(lixo / "files" / "orfao.txt", "o");
  TEST_CHECK(!lx.restaurar("orfao.txt").ok && fs::exists(lixo / "files" / "orfao.txt"));

  // apagar definitivo e esvaziar (a confirmação é da janela; aqui só a lógica)
  TEST_CHECK(lx.apagarDefinitivo("orfao.txt").ok && !fs::exists(lixo / "files" / "orfao.txt"));
  escrever(lixo / "info" / "so-info.trashinfo", "[Trash Info]\n");
  TEST_CHECK(lx.esvaziar() == 2); // "relatório final.txt.2" e "elo"
  TEST_CHECK(lx.listar().empty());
  TEST_CHECK(!fs::exists(lixo / "info" / "so-info.trashinfo"));
  TEST_CHECK(fs::exists(docs / "pasta"));    // o que foi restaurado não é tocado
  TEST_CHECK(fs::exists(tmp / "fora.txt"));

  // renomear
  escrever(docs / "a.txt", "A");
  escrever(docs / "b.txt", "B");
  auto rn = ArquivosRenomear::aplicar(docs / "a.txt", "c.txt");
  TEST_CHECK(rn.ok && rn.novo == docs / "c.txt" && ler(docs / "c.txt") == "A" && !fs::exists(docs / "a.txt"));
  rn = ArquivosRenomear::aplicar(docs / "c.txt", "b.txt"); // não sobrescreve
  TEST_CHECK(!rn.ok && ler(docs / "b.txt") == "B" && ler(docs / "c.txt") == "A");
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "c.txt", "").ok);
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "c.txt", "   ").ok);
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "c.txt", "x/y").ok);
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "c.txt", "..").ok);
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "c.txt", std::string(256, 'a')).ok);
  TEST_CHECK(ArquivosRenomear::aplicar(docs / "c.txt", "c.txt").ok); // mesmo nome: nada a fazer
  rn = ArquivosRenomear::aplicar(docs / "c.txt", "  d ção.txt  ");
  TEST_CHECK(rn.ok && rn.novo == docs / "d ção.txt" && fs::exists(docs / "d ção.txt"));
  TEST_CHECK(!ArquivosRenomear::aplicar(docs / "inexistente", "z").ok);

  fs::remove_all(tmp);
  return 0;
}
