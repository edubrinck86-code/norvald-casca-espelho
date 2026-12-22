// 21/12/2026: Cofre › Senhas guardadas: nome, origem, busca, agrupamento, expiração e texto exibível.
#include "shell/norvald/cofre_logica.h"
#include "shell/norvald/cofre_prazo.h"
#include "tests/test_check.h"

using namespace norvald;
using namespace std::chrono_literals;

int main() {
  const CofreItem site{.caminho = "/i/1", .rotulo = "",
                       .atributos = {{"signon_realm", "https://ana:x@exemplo.com.br:8443/entrar?token=abc"},
                                     {"username_value", "ana"}}};
  TEST_CHECK(CofreLogica::origem(site) == "exemplo.com.br:8443"); // sem usuário, caminho nem token da URL
  TEST_CHECK(CofreLogica::nome(site) == "exemplo.com.br:8443");
  TEST_CHECK(CofreLogica::subtitulo(site) == "exemplo.com.br:8443 · ana");

  const CofreItem app{.caminho = "/i/2", .rotulo = "Agência", .atributos = {{"application", "chrome"}}};
  TEST_CHECK(CofreLogica::nome(app) == "Agência");
  TEST_CHECK(CofreLogica::origem(app) == "chrome");
  TEST_CHECK(CofreLogica::nome(CofreItem{}) == "Sem nome");

  TEST_CHECK(CofreLogica::bate(app, ""));
  TEST_CHECK(CofreLogica::bate(app, "AGENCIA"));
  TEST_CHECK(CofreLogica::bate(app, "chro"));
  TEST_CHECK(CofreLogica::bate(site, "ana"));
  TEST_CHECK(!CofreLogica::bate(site, "token")); // o que foi cortado da URL não é pesquisado

  const std::vector<CofreColecao> todas{
      {.caminho = "/c/zeta", .rotulo = "Zeta", .trancada = true, .padrao = false, .itens = {}},
      {.caminho = "/c/session", .rotulo = "", .trancada = false, .padrao = false, .itens = {}},
      {.caminho = "/c/login", .rotulo = "Login", .trancada = false, .padrao = true, .itens = {site, app}},
      {.caminho = "/c/beta", .rotulo = "Beta", .trancada = false, .padrao = false, .itens = {}},
  };
  const auto g = CofreLogica::agrupar(todas, "");
  TEST_CHECK(g.size() == 3); // o temporário vazio some
  TEST_CHECK(g[0].rotulo == "Login" && g[1].rotulo == "Beta" && g[2].rotulo == "Zeta");
  TEST_CHECK(g[0].itens[0].rotulo == "Agência");
  const auto b = CofreLogica::agrupar(todas, "chrome");
  TEST_CHECK(b.size() == 1 && b[0].itens.size() == 1);
  TEST_CHECK(CofreLogica::agrupar(todas, "nada disso").empty());

  CofrePrazo p;
  TEST_CHECK(!p.vale(0ms));
  p.iniciar(10s, 2min);
  TEST_CHECK(p.vale(10s) && p.vale(129s));
  TEST_CHECK(!p.vale(130s));
  TEST_CHECK(!p.vale(9s)); // relógio que volta não autoriza
  p.encerrar();
  TEST_CHECK(!p.vale(11s));

  TEST_CHECK(CofreLogica::ehTexto("senha çã 1\n"));
  TEST_CHECK(!CofreLogica::ehTexto(std::string_view("a\0b", 3)));
  TEST_CHECK(!CofreLogica::ehTexto("\xff\xfe"));
  TEST_CHECK(!CofreLogica::ehTexto("\xc3"));
  return 0;
}
