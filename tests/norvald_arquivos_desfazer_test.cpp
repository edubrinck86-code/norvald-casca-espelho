// 22/12/2026: Cmd+Z do Arquivos, sempre em diretório temporário.
#include "shell/norvald/arquivos_desfazer.h"
#include "shell/norvald/arquivos_recortar.h"
#include "shell/norvald/arquivos_renomear.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;
using Tipo = ArquivosDesfazer::Passo::Tipo;

int main() {
  const fs::path t = fs::temp_directory_path() / ("norvald-desfazer-" + std::to_string(::getpid()));
  fs::remove_all(t);
  fs::create_directories(t / "a");
  fs::create_directories(t / "b");
  const auto cria = [](const fs::path& p) { std::ofstream(p) << p.filename().string(); };
  for (const char* n : {"1", "2", "3"}) cria(t / "a" / n);
  const ArquivosLixeira lx(t / "Trash");
  ArquivosDesfazer d;
  TEST_CHECK(!d.desfazer(lx).havia);

  // dois movidos de uma vez voltam de uma vez
  std::vector<ArquivosDesfazer::Passo> passos;
  for (const char* n : {"1", "2"}) {
    TEST_CHECK(ArquivosRecortar::moverParaPasta(t / "a" / n, t / "b").ok);
    passos.push_back({.tipo = Tipo::Mover, .antes = t / "a" / n, .agora = t / "b" / n});
  }
  d.registrar(passos);
  // e um renomeado por cima: o último desfaz primeiro
  TEST_CHECK(ArquivosRenomear::aplicar(t / "a/3", "três").ok);
  d.registrar({{.tipo = Tipo::Renomear, .antes = t / "a/3", .agora = t / "a/três"}});
  TEST_CHECK(d.desfazer(lx).voltaram.size() == 1 && fs::exists(t / "a/3") && fs::exists(t / "b/1"));
  TEST_CHECK(d.desfazer(lx).voltaram.size() == 2 && fs::exists(t / "a/1") && fs::exists(t / "a/2"));
  TEST_CHECK(!d.ha());

  // nunca sobrescreve: o lugar foi ocupado, o arquivo fica onde está e o motivo aparece
  TEST_CHECK(ArquivosRecortar::moverParaPasta(t / "a/1", t / "b").ok);
  d.registrar({{.tipo = Tipo::Mover, .antes = t / "a/1", .agora = t / "b/1"}});
  std::ofstream(t / "a/1") << "novo";
  const auto r = d.desfazer(lx);
  TEST_CHECK(r.havia && r.voltaram.empty() && !r.erro.empty() && fs::exists(t / "b/1"));

  // lixeira: volta; e se o nome lá dentro já é de outro arquivo, não mexe nele
  auto fora = lx.enviar(t / "a/2");
  TEST_CHECK(fora.ok);
  d.registrar({{.tipo = Tipo::Lixeira, .antes = t / "a/2", .noLixo = fora.nome}});
  TEST_CHECK(d.desfazer(lx).voltaram.size() == 1 && fs::exists(t / "a/2"));
  fora = lx.enviar(t / "a/2");
  d.registrar({{.tipo = Tipo::Lixeira, .antes = t / "a/2", .noLixo = fora.nome}});
  TEST_CHECK(lx.apagarDefinitivo(fora.nome).ok);
  cria(t / "b/2");
  TEST_CHECK(lx.enviar(t / "b/2").nome == fora.nome);
  TEST_CHECK(d.desfazer(lx).voltaram.empty() && !fs::exists(t / "b/2") && !fs::exists(t / "a/2"));

  d.registrar({}); // ação que não fez nada não vira um desfazer vazio
  TEST_CHECK(!d.ha());
  fs::remove_all(t);
}
