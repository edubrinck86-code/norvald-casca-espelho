// 22/12/2026: o pedido do portal traduzido para a janela, os filtros e o endereço devolvido.
#include "dbus/portal/seletor_portal.h"
#include "shell/norvald/arquivos_escolha.h"
#include "tests/test_check.h"

using namespace norvald;
using Tipo = PedidoEscolha::Tipo;

namespace {
  std::vector<std::uint8_t> comZero(std::string s) {
    s.push_back('\0');
    return {s.begin(), s.end()};
  }
} // namespace

int main() {
  const FiltroEscolha livros{.nome = "Livros", .globs = {"*.epub"}, .mimes = {"application/pdf"}};
  TEST_CHECK(livros.aceita("/x/Poe.EPUB"));
  TEST_CHECK(livros.aceita("/x/artigo.pdf"));
  TEST_CHECK(!livros.aceita("/x/foto.png"));
  TEST_CHECK((FiltroEscolha{.mimes = {"image/*"}}.aceita("a.png")));
  TEST_CHECK(!(FiltroEscolha{.mimes = {"image/*"}}.aceita("a.pdf")));
  TEST_CHECK(FiltroEscolha{}.aceita("qualquer.coisa"));

  TEST_CHECK(uriDoArquivo("/a b/ç#1%.pdf") == "file:///a%20b/%C3%A7%231%25.pdf");
  TEST_CHECK(uriDoArquivo("/pasta/") == "file:///pasta");
  TEST_CHECK(uriDoArquivo("/") == "file:///");

  TEST_CHECK((PedidoEscolha{.botao = "_Adicionar"}.verbo() == "Adicionar"));
  TEST_CHECK((PedidoEscolha{.botao = "a__b"}.verbo() == "a_b"));
  TEST_CHECK((PedidoEscolha{.tipo = Tipo::Salvar}.verbo() == "Salvar"));

  using S = SeletorPortal;
  const S::Filtro pdf{"PDF", std::vector<S::Regra>{S::Regra{0U, "*.pdf"}}};
  const S::Filtro tudo{"Tudo", std::vector<S::Regra>{S::Regra{0U, "*"}, S::Regra{1U, "image/png"}}};
  S::Resultados o;
  o.emplace("multiple", sdbus::Variant(true));
  o.emplace("filters", sdbus::Variant(std::vector<S::Filtro>{pdf, tudo}));
  o.emplace("current_filter", sdbus::Variant(tudo));
  o.emplace("current_folder", sdbus::Variant(comZero("/tmp/a")));
  o.emplace("accept_label", sdbus::Variant(7)); // tipo errado: ignora, não derruba a casca
  const auto p = S::traduzir(Tipo::Abrir, "wayland:abc", "Adicionar", o);
  TEST_CHECK(p.tipo == Tipo::Abrir && p.varios && p.pasta == "/tmp/a" && p.botao.empty());
  TEST_CHECK(p.filtros.size() == 2 && p.filtro == 1 && p.filtros[1].mimes.size() == 1);

  S::Resultados d;
  d.emplace("directory", sdbus::Variant(true));
  TEST_CHECK(S::traduzir(Tipo::Abrir, "", "", d).tipo == Tipo::Pasta);

  S::Resultados salvar;
  salvar.emplace("current_file", sdbus::Variant(comZero("/tmp/b/nota.md")));
  const auto q = S::traduzir(Tipo::Salvar, "", "", salvar);
  TEST_CHECK(q.pasta == "/tmp/b" && q.nome == "nota.md" && !q.varios);
  S::Resultados malandro;
  malandro.emplace("current_name", sdbus::Variant(std::string("../../.bashrc")));
  TEST_CHECK(S::traduzir(Tipo::Salvar, "", "", malandro).nome == ".bashrc");
}
