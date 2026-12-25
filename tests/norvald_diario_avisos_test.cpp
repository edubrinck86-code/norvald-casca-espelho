// Norvald OS: o diário dos avisos (24/12/2026). Gente e mensagens inventadas.

#include "shell/norvald/diario_avisos.h"
#include "test_check.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <sys/stat.h>

namespace fs = std::filesystem;
using norvald::MarcoDoAviso;

int main() {
  TEST_CHECK(norvald::marcasDoAviso("Ligue, é URGENTE!").urgente);
  TEST_CHECK(norvald::marcasDoAviso("up").up && norvald::marcasDoAviso("Up up").up);
  TEST_CHECK(!norvald::marcasDoAviso("dá um up nisso").up && !norvald::marcasDoAviso("").up);
  TEST_CHECK(!norvald::marcasDoAviso("urgentemente").urgente);

  char modelo[] = "/tmp/norvald-diario-XXXXXX";
  const fs::path raiz = ::mkdtemp(modelo);
  const fs::path pasta = raiz / "diario";
  fs::create_directories(pasta);
  std::ofstream(pasta / "2026-01-01.jsonl") << "velho\n";
  std::ofstream(pasta / "minhas-notas.txt") << "fica\n";

  const auto t0 = std::chrono::system_clock::from_time_t(1798200000); // 25/12/2026, UTC
  norvald::DiarioDeAvisos diario(pasta);
  Notification a{};
  a.id = 7;
  a.appName = "WhatsApp";
  a.summary = "Oficina";
  a.body = "segredo-do-corpo urgente 42?";
  diario.anotar(a, MarcoDoAviso::Chegou, true, t0);
  diario.anotar(a, MarcoDoAviso::Abriu, true, t0 + std::chrono::seconds(12));
  diario.anotar(a, MarcoDoAviso::Dispensou, true, t0 + std::chrono::seconds(12)); // o fechamento que vem com o clique
  Notification b{};
  b.id = 8;
  b.appName = "Navegador";
  b.summary = "titulo-que-e-conteudo";
  diario.anotar(b, MarcoDoAviso::Chegou, false, t0);
  diario.anotar(b, MarcoDoAviso::Expirou, false, t0 + std::chrono::seconds(6));
  diario.anotar(b, MarcoDoAviso::Abriu, false, t0 + std::chrono::seconds(60)); // depois, pelo histórico
  Notification c{};
  c.id = 99;
  diario.anotar(c, MarcoDoAviso::Dispensou, false, t0); // chegou antes de a casca subir: não inventa

  std::string tudo;
  fs::path arquivo;
  for (const auto& e : fs::directory_iterator(pasta)) {
    if (e.path().extension() == ".jsonl") arquivo = e.path();
  }
  {
    std::ifstream f(arquivo);
    std::stringstream s;
    s << f.rdbuf();
    tudo = s.str();
  }
  std::vector<nlohmann::json> ls;
  std::istringstream linhas(tudo);
  for (std::string l; std::getline(linhas, l);) ls.push_back(nlohmann::json::parse(l));
  TEST_CHECK(ls.size() == 5);
  TEST_CHECK(ls[0]["quem"] == "Oficina" && ls[0]["urgente"] == true && ls[0]["numero"] == true && ls[0]["nao_perturbe"] == true);
  TEST_CHECK(ls[1]["marco"] == "abriu" && ls[1]["segundos"] == 12 && ls[1]["aviso"] == ls[0]["aviso"]);
  TEST_CHECK(ls[2]["quem"] == "");
  TEST_CHECK(ls[3]["marco"] == "expirou" && ls[4]["marco"] == "abriu");
  TEST_CHECK(tudo.find("segredo-do-corpo") == std::string::npos && tudo.find("titulo-que-e-conteudo") == std::string::npos);

  struct stat st{};
  TEST_CHECK(::stat(arquivo.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);
  TEST_CHECK(::stat(pasta.c_str(), &st) == 0 && (st.st_mode & 0777) == 0700);
  TEST_CHECK(!fs::exists(pasta / "2026-01-01.jsonl"));
  TEST_CHECK(fs::exists(pasta / "minhas-notas.txt"));
  fs::remove_all(raiz);
  return 0;
}
