// 21/12/2026 (v4, U2): a máquina de estados da ilha com os tempos de intenção (250 ms para espiar, 300 ms de folga).
#include "shell/norvald/ilha_maquina.h"
#include "tests/test_check.h"

using norvald::IlhaAcao;
using norvald::IlhaEstado;
using norvald::IlhaMaquina;

int main() {
  // mouse parado 250 ms na pílula espia; antes disso, não
  {
    IlhaMaquina m;
    m.pilulaEntrou(1000);
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
    TEST_CHECK(m.prazo().value() == 1250);
    TEST_CHECK(m.avancar(1249) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.avancar(1250) == IlhaAcao::Espiar);
    TEST_CHECK(m.estado() == IlhaEstado::Espiada);
  }
  // mexer empurra o prazo: "parado" é sem movimento por 250 ms
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.pilulaMoveu(200);
    m.pilulaMoveu(400);
    TEST_CHECK(m.avancar(500) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.prazo().value() == 650);
    TEST_CHECK(m.avancar(650) == IlhaAcao::Espiar);
  }
  // passar pela pílula sem parar não espia
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.pilulaSaiu(100);
    TEST_CHECK(!m.prazo().has_value());
    TEST_CHECK(m.avancar(10000) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
  }
  // outro painel aberto (Central, Rápido): não espia por cima
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.outroPainelAberto(true);
    TEST_CHECK(m.avancar(1000) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
  }
  // espiada: sair da pílula e do painel recolhe com folga de 300 ms
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    TEST_CHECK(m.avancar(250) == IlhaAcao::Espiar);
    TEST_CHECK(!m.prazo().has_value()); // ponteiro ainda na pílula
    m.pilulaSaiu(1000);
    TEST_CHECK(m.prazo().value() == 1300);
    TEST_CHECK(m.avancar(1299) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.avancar(1300) == IlhaAcao::Recolher);
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
  }
  // da pílula para o painel dentro da folga: continua espiada
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.pilulaSaiu(1000);
    m.painelEntrou(1100);
    TEST_CHECK(!m.prazo().has_value());
    TEST_CHECK(m.avancar(5000) == IlhaAcao::Nenhuma);
    TEST_CHECK(m.estado() == IlhaEstado::Espiada);
  }
  // trocar de cartão dentro do painel (saiu + entrou no mesmo instante) não recolhe
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.pilulaSaiu(300);
    m.painelEntrou(400);
    m.painelSaiu(2000);
    m.painelEntrou(2000);
    TEST_CHECK(!m.prazo().has_value());
    TEST_CHECK(m.avancar(9000) == IlhaAcao::Nenhuma);
  }
  // sair do painel e voltar para a pílula antes da folga cancela o recolher
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.pilulaSaiu(300);
    m.painelEntrou(350);
    m.painelSaiu(1000);
    TEST_CHECK(m.prazo().value() == 1300);
    m.pilulaEntrou(1200);
    TEST_CHECK(!m.prazo().has_value());
    TEST_CHECK(m.avancar(2000) == IlhaAcao::Nenhuma);
  }
  // clique: o meio abre, a ilha fica "aberta", sem espiar nem recolher; ao fechar, só espia depois de novo movimento
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.meioAberto();
    TEST_CHECK(m.estado() == IlhaEstado::Aberta);
    m.pilulaMoveu(400);
    TEST_CHECK(!m.prazo().has_value());
    m.meioFechado();
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
    TEST_CHECK(!m.prazo().has_value()); // o mouse ficou parado na pílula: não espia sozinho
    m.pilulaMoveu(900);
    TEST_CHECK(m.prazo().value() == 1150);
  }
  // ordem tanto faz: o meio abrir antes ou depois de a espiada fechar dá o mesmo
  {
    IlhaMaquina a;
    a.pilulaEntrou(0);
    a.avancar(250);
    a.meioAberto();
    a.espiadaFechadaDeFora();
    TEST_CHECK(a.estado() == IlhaEstado::Aberta);
    IlhaMaquina b;
    b.pilulaEntrou(0);
    b.avancar(250);
    b.espiadaFechadaDeFora();
    b.meioAberto();
    TEST_CHECK(b.estado() == IlhaEstado::Aberta);
  }
  // meio fechando depois de a espiada ter fechado de fora não derruba um estado que não é dele
  {
    IlhaMaquina m;
    m.buscaAberta();
    m.meioFechado();
    TEST_CHECK(m.estado() == IlhaEstado::Busca);
    m.buscaFechada();
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
  }
  // busca durante a espiada: a espiada cede, e o prazo de recolher some
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.pilulaSaiu(300);
    m.buscaAberta();
    TEST_CHECK(m.estado() == IlhaEstado::Busca);
    TEST_CHECK(!m.prazo().has_value());
    TEST_CHECK(m.avancar(9000) == IlhaAcao::Nenhuma);
  }
  // o PanelManager fechou a espiada (outro painel abriu): volta a compacta e não espia de novo sem movimento
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    m.avancar(250);
    m.espiadaFechadaDeFora();
    TEST_CHECK(m.estado() == IlhaEstado::Compacta);
    TEST_CHECK(!m.prazo().has_value());
  }
  // tempos próprios
  {
    IlhaMaquina m(norvald::IlhaTempos{.intencaoMs = 100, .folgaMs = 50});
    m.pilulaEntrou(0);
    TEST_CHECK(m.avancar(100) == IlhaAcao::Espiar);
    m.pilulaSaiu(200);
    TEST_CHECK(m.avancar(250) == IlhaAcao::Recolher);
  }
  // 22/12 (ele: "funciona quando quer"): recolher com a marca de outro painel ligada não pode travar a ilha.
  // Quem chama relê a marca antes de pedir o prazo; com ela desligada, a entrada seguinte volta a ter prazo.
  {
    IlhaMaquina m;
    m.pilulaEntrou(0);
    TEST_CHECK(m.avancar(250) == IlhaAcao::Espiar);
    m.pilulaSaiu(300);
    m.outroPainelAberto(true); // o painel da própria ilha estava aberto no disparo
    TEST_CHECK(m.avancar(600) == IlhaAcao::Recolher);
    m.pilulaEntrou(1000);
    TEST_CHECK(!m.prazo().has_value()); // marca presa: era aqui que travava
    m.outroPainelAberto(false);         // releitura
    TEST_CHECK(m.prazo().value() == 1250);
    TEST_CHECK(m.avancar(1250) == IlhaAcao::Espiar);
  }
  return 0;
}
