#include "shell/dock/dock_espiada_recentes.h"
#include "shell/dock/dock_espiada_tempos.h"
#include "tests/test_check.h"

#include <string>

namespace {

  using shell::dock::EspiadaTempos;
  using Tipo = EspiadaTempos::AcaoTipo;

  void testaIntencaoDe650ms() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(2, 1000);
    TEST_CHECK(t.avancar(1649).tipo == Tipo::Nada);
    const auto a = t.avancar(1650);
    TEST_CHECK(a.tipo == Tipo::Abrir);
    TEST_CHECK(a.item == 2);
    TEST_CHECK(t.aberta());
    TEST_CHECK(t.avancar(2000).tipo == Tipo::Nada); // só abre uma vez
  }

  void testaMovimentoRecomecaAEspera() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(0, 0);
    t.ponteiroMoveuNoItem(300);
    TEST_CHECK(t.avancar(900).tipo == Tipo::Nada); // não estava parado
    TEST_CHECK(t.avancar(950).tipo == Tipo::Abrir);
  }

  void testaSairAntesNaoAbre() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(1, 0);
    t.ponteiroSaiuDoItem(200);
    TEST_CHECK(t.avancar(1000).tipo == Tipo::Nada);
    TEST_CHECK(!t.aberta());
    TEST_CHECK(!t.proximoPrazoMs().has_value());
  }

  void testaFolgaDe260ms() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(1, 0);
    TEST_CHECK(t.avancar(650).tipo == Tipo::Abrir);
    t.ponteiroSaiuDoItem(1000);
    TEST_CHECK(t.avancar(1259).tipo == Tipo::Nada);
    TEST_CHECK(t.avancar(1260).tipo == Tipo::Fechar);
    TEST_CHECK(!t.aberta());
  }

  void testaCruzarOVaoAteOPainel() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(1, 0);
    (void)t.avancar(650);
    t.ponteiroSaiuDoItem(1000);
    t.ponteiroEntrouNoPainel(); // chegou dentro da folga
    TEST_CHECK(t.avancar(5000).tipo == Tipo::Nada);
    TEST_CHECK(t.aberta());
    t.ponteiroSaiuDoPainel(6000);
    TEST_CHECK(t.avancar(6259).tipo == Tipo::Nada);
    TEST_CHECK(t.avancar(6260).tipo == Tipo::Fechar);
  }

  // 24/12: da espiada de um app aberto para um app fechado, o painel ficava e o nome do fechado não aparecia
  void testaAppSemJanelaFechaAEspiadaDoOutro() {
    EspiadaTempos t;
    TEST_CHECK(!t.cedeParaItemSemJanela(4)); // nada aberto, nada a fechar
    t.ponteiroEntrouNoItem(1, 0);
    (void)t.avancar(650);
    TEST_CHECK(!t.cedeParaItemSemJanela(1)); // o próprio dono não cede
    t.ponteiroSaiuDoItem(700);
    TEST_CHECK(t.cedeParaItemSemJanela(4));
    TEST_CHECK(!t.aberta());
    TEST_CHECK(!t.proximoPrazoMs().has_value());
  }

  void testaVoltarAoMesmoIconeMantem() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(3, 0);
    (void)t.avancar(650);
    t.ponteiroSaiuDoItem(600);
    t.ponteiroEntrouNoItem(3, 700);
    TEST_CHECK(t.avancar(2000).tipo == Tipo::Nada);
    TEST_CHECK(t.aberta());
    TEST_CHECK(t.itemAberto() == 3);
  }

  void testaTrocarDeAppEsperaOutros650() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(3, 0);
    (void)t.avancar(650);
    t.ponteiroSaiuDoItem(600);
    t.ponteiroEntrouNoItem(4, 650);
    TEST_CHECK(t.avancar(1299).tipo == Tipo::Nada);
    const auto a = t.avancar(1300);
    TEST_CHECK(a.tipo == Tipo::Abrir);
    TEST_CHECK(a.item == 4);
  }

  void testaCliqueFechaNaHora() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(1, 0);
    (void)t.avancar(650);
    t.clicou();
    TEST_CHECK(!t.aberta());
    TEST_CHECK(!t.proximoPrazoMs().has_value());
    t.ponteiroEntrouNoItem(1, 500);
    t.clicou(); // clique durante a espera cancela a abertura
    TEST_CHECK(t.avancar(2000).tipo == Tipo::Nada);
  }

  void testaProximoPrazo() {
    EspiadaTempos t;
    t.ponteiroEntrouNoItem(1, 100);
    TEST_CHECK(t.proximoPrazoMs().value() == 750);
  }

  const char* kXbel = R"(<?xml version="1.0"?>
<xbel version="1.0" xmlns:bookmark="x" xmlns:mime="y">
  <bookmark href="file:///home/e/Pasta%20A" added="2026-12-01T10:00:00Z" modified="2026-12-01T10:00:00Z" visited="2026-12-01T10:00:00Z">
    <info><metadata owner="o"><mime:mime-type type="inode/directory"/></metadata></info>
  </bookmark>
  <bookmark href="file:///home/e/a%20&amp;%20b.pdf" added="2026-12-02T10:00:00Z" modified="2026-12-02T10:00:00Z" visited="2026-12-02T10:00:00Z">
    <info><metadata owner="o"><mime:mime-type type="application/pdf"/></metadata></info>
  </bookmark>
  <bookmark href="file:///home/e/foto.png" added="2026-12-03T10:00:00Z" modified="2026-12-03T10:00:00Z" visited="2026-12-03T10:00:00Z">
    <info><metadata owner="o"><mime:mime-type type="image/png"/></metadata></info>
  </bookmark>
  <bookmark href="file:///home/e/a%20&amp;%20b.pdf" added="2026-12-04T10:00:00Z" modified="2026-12-04T10:00:00Z" visited="2026-12-04T10:00:00Z">
    <info><metadata owner="o"><mime:mime-type type="application/pdf"/></metadata></info>
  </bookmark>
  <bookmark href="file:///home/e/nota.md" added="2026-12-05T10:00:00Z" modified="2026-12-05T10:00:00Z" visited="2026-12-05T10:00:00Z">
    <info><metadata owner="o"><mime:mime-type type="text/markdown"/></metadata></info>
  </bookmark>
</xbel>)";

  void testaRecentesTudo() {
    const auto r = shell::dock::recentesDoXbel(kXbel, shell::dock::FiltroRecentes::Tudo, 4);
    TEST_CHECK(r.size() == 4);
    TEST_CHECK(r[0].nome == "nota.md");               // mais novo primeiro
    TEST_CHECK(r[1].caminho == "/home/e/a & b.pdf");  // decodifica %20 e &amp;, sem repetir
    TEST_CHECK(r[2].nome == "foto.png");
    TEST_CHECK(r[3].caminho == "/home/e/Pasta A");
  }

  void testaRecentesDocumentos() {
    const auto r = shell::dock::recentesDoXbel(kXbel, shell::dock::FiltroRecentes::Documentos, 4);
    TEST_CHECK(r.size() == 2); // sem pasta e sem imagem
    TEST_CHECK(r[0].nome == "nota.md");
    TEST_CHECK(r[1].nome == "a & b.pdf");
  }

  void testaLimiteDeRecentes() {
    const auto r = shell::dock::recentesDoXbel(kXbel, shell::dock::FiltroRecentes::Tudo, 1);
    TEST_CHECK(r.size() == 1);
  }

  void testaAppsComRecentes() {
    shell::dock::FiltroRecentes f{};
    TEST_CHECK(shell::dock::appTemRecentes("norvald.arquivos", f));
    TEST_CHECK(f == shell::dock::FiltroRecentes::Tudo);
    TEST_CHECK(shell::dock::appTemRecentes("norvald-leitor.desktop", f));
    TEST_CHECK(f == shell::dock::FiltroRecentes::Documentos);
    TEST_CHECK(!shell::dock::appTemRecentes("firefox", f));
  }

} // namespace

int main() {
  testaIntencaoDe650ms();
  testaMovimentoRecomecaAEspera();
  testaSairAntesNaoAbre();
  testaFolgaDe260ms();
  testaCruzarOVaoAteOPainel();
  testaAppSemJanelaFechaAEspiadaDoOutro();
  testaVoltarAoMesmoIconeMantem();
  testaTrocarDeAppEsperaOutros650();
  testaCliqueFechaNaHora();
  testaProximoPrazo();
  testaRecentesTudo();
  testaRecentesDocumentos();
  testaLimiteDeRecentes();
  testaAppsComRecentes();
  return 0;
}
