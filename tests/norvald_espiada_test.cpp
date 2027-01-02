// A espiada: quando abre e fecha (250 ms parado, 300 ms de folga), o que diz do próximo compromisso e a roda do mouse.
#include "shell/norvald/espiada_dados.h"
#include "shell/norvald/espiada_maquina.h"
#include "shell/norvald/espiada_medidas.h"
#include "tests/test_check.h"

#include <cstdlib>
#include <ctime>

using namespace std::chrono;
using norvald::espiada::Acao;
using norvald::espiada::Maquina;

namespace {
  system_clock::time_point as(int h, int m) { return system_clock::time_point{} + hours(h) + minutes(m); }

  CalendarEvent
  evento(const char* titulo, system_clock::time_point ini, minutes dur, bool diaTodo = false, bool recusado = false) {
    CalendarEvent e;
    e.title = titulo;
    e.start = ini;
    e.end = ini + dur;
    e.allDay = diaTodo;
    e.declined = recusado;
    return e;
  }

  void maquina() {
    { // parado 250 ms espia; antes disso, não; mexer empurra o prazo
      Maquina m;
      m.pilulaEntrou(1000);
      TEST_CHECK(m.avancar(1249) == Acao::Nenhuma);
      m.pilulaMoveu(1200);
      TEST_CHECK(m.prazo().value() == 1450);
      TEST_CHECK(m.avancar(1450) == Acao::Espiar);
      TEST_CHECK(m.espiando());
    }
    { // passar sem parar não espia
      Maquina m;
      m.pilulaEntrou(0);
      m.pilulaSaiu(100);
      TEST_CHECK(!m.prazo().has_value());
      TEST_CHECK(m.avancar(10000) == Acao::Nenhuma);
    }
    { // com outro painel aberto não espia por cima
      Maquina m;
      m.pilulaEntrou(0);
      m.outroPainelAberto(true);
      TEST_CHECK(m.avancar(1000) == Acao::Nenhuma);
    }
    { // da pílula para o painel dentro da folga continua; sair dos dois recolhe em 300 ms
      Maquina m;
      m.pilulaEntrou(0);
      m.avancar(250);
      m.pilulaSaiu(1000);
      TEST_CHECK(m.prazo().value() == 1300);
      m.painelEntrou();
      TEST_CHECK(!m.prazo().has_value());
      m.painelSaiu(2000);
      m.painelEntrou(); // trocou de peça dentro do painel
      TEST_CHECK(m.avancar(9000) == Acao::Nenhuma);
      m.painelSaiu(9000);
      TEST_CHECK(m.avancar(9299) == Acao::Nenhuma);
      TEST_CHECK(m.avancar(9300) == Acao::Recolher);
      TEST_CHECK(!m.espiando());
    }
    { // clicou e a ilha abriu: com o mouse ainda na hora, só espia de novo depois de um movimento
      Maquina m;
      m.pilulaEntrou(0);
      m.avancar(250);
      m.fechadaDeFora();
      TEST_CHECK(!m.espiando() && !m.prazo().has_value());
      m.pilulaMoveu(900);
      TEST_CHECK(m.prazo().value() == 1150);
    }
  }

  void compromissos() {
    using norvald::espiada::proximo;
    // o mais próximo no futuro; recusado e dia todo ficam de fora
    const auto p = proximo(
        {evento("Depois", as(16, 0), minutes(60)), evento("Aula", as(14, 0), minutes(60)),
         evento("Recusado", as(5, 0), minutes(30), false, true), evento("Feriado", as(0, 0), hours(24), true)},
        as(3, 0)
    );
    TEST_CHECK(p.ha && p.titulo == "Aula");
    TEST_CHECK(p.numero == "11" && p.unidade == "h");
    TEST_CHECK(p.horario == "Das 14:00 às 15:00");
    TEST_CHECK(p.depois == "Depois, às 16:00, Depois");
    TEST_CHECK(p.fracaoDaHora == 0.0F);
    // em andamento conta o que falta para acabar
    const auto a = proximo({evento("Reunião", as(13, 30), minutes(60))}, as(14, 0));
    TEST_CHECK(a.numero == "30" && a.unidade == "min p/ fim" && a.fracaoDaHora == 0.5F);
    // outro dia leva a data
    const auto o = proximo({evento("Viagem", as(50, 0), minutes(60))}, as(1, 0));
    TEST_CHECK(o.numero == "2" && o.unidade == "dias" && o.horario == "03/01, das 02:00 às 03:00");
    TEST_CHECK(!proximo({evento("Passou", as(1, 0), minutes(5))}, as(14, 0)).ha);
  }

  void medidas() {
    using namespace norvald::espiada;
    // a roda que anda junto do clique não vira a página; a de verdade, depois, vira
    TEST_CHECK(!rodaVale(0) && !rodaVale(699) && rodaVale(700));
    TEST_CHECK(mola(0.0F) == 0.0F && mola(1.0F) == 1.0F);
    TEST_CHECK(!tempo(0, 0).ha); // rádio não tem barra
    TEST_CHECK(tempo(30'000'000, 60'000'000).fracao == 0.5F);
    Notification n;
    n.appName = "WhatsApp";
    TEST_CHECK(tom(n) == Tom::Zap);
    n.urgency = Urgency::Critical;
    TEST_CHECK(tom(n) == Tom::Urgente);
  }
} // namespace

int main() {
  setenv("TZ", "UTC", 1); // as horas do teste são em UTC, sem depender da máquina
  tzset();
  maquina();
  compromissos();
  medidas();
  return 0;
}
