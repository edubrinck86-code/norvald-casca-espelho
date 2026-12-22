// 21/12/2026 (v4, U2): o que os cartões da ilha dizem (Próximo, Avisos) e a divisão da largura entre eles.
#include "shell/norvald/ilha_cartoes.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/ilha_medidas.h"
#include "tests/test_check.h"

#include <cmath>
#include <cstdlib>
#include <ctime>

using namespace std::chrono;

namespace {
  system_clock::time_point as(int h, int m) { return system_clock::time_point{} + hours(h) + minutes(m); }

  CalendarEvent evento(const char* titulo, system_clock::time_point ini, minutes dur, bool diaTodo = false,
                       bool recusado = false) {
    CalendarEvent e;
    e.title = titulo;
    e.start = ini;
    e.end = ini + dur;
    e.allDay = diaTodo;
    e.declined = recusado;
    return e;
  }
} // namespace

int main() {
  setenv("TZ", "UTC", 1); // as horas do teste são em UTC, sem depender da máquina
  tzset();

  // o mais próximo no futuro; recusado e dia todo ficam de fora
  {
    const auto agora = as(3, 0);
    const auto p = norvald::proximoCompromisso(
        {evento("Depois", as(16, 0), minutes(60)), evento("Python e inglês", as(14, 0), minutes(60)),
         evento("Recusado", as(5, 0), minutes(30), false, true), evento("Feriado", as(0, 0), hours(24), true)},
        agora);
    TEST_CHECK(p.ha);
    TEST_CHECK(p.titulo == "Python e inglês");
    TEST_CHECK(p.hora == "14:00");
    TEST_CHECK(p.quando == "daqui a 11 h");
    TEST_CHECK(!p.emAndamento);
  }
  // em andamento ganha de um futuro mais cedo na lista
  {
    const auto p = norvald::proximoCompromisso(
        {evento("Mais tarde", as(15, 0), minutes(30)), evento("Reunião", as(13, 30), minutes(60))}, as(14, 0));
    TEST_CHECK(p.titulo == "Reunião");
    TEST_CHECK(p.emAndamento);
    TEST_CHECK(p.quando == "em andamento");
  }
  // o que já acabou não conta; sem nada, `ha` é falso
  {
    const auto p = norvald::proximoCompromisso({evento("Velho", as(8, 0), minutes(60))}, as(12, 0));
    TEST_CHECK(!p.ha);
    TEST_CHECK(!norvald::proximoCompromisso({}, as(12, 0)).ha);
  }
  // o texto do "quando"
  TEST_CHECK(norvald::textoQuando(0) == "agora");
  TEST_CHECK(norvald::textoQuando(-5) == "agora");
  TEST_CHECK(norvald::textoQuando(25) == "daqui a 25 min");
  TEST_CHECK(norvald::textoQuando(60) == "daqui a 1 h");
  TEST_CHECK(norvald::textoQuando(11 * 60 + 59) == "daqui a 11 h");
  TEST_CHECK(norvald::textoQuando(50 * 60) == "daqui a 2 d");
  // o fio do dia: 3 h = 12,5%
  TEST_CHECK(std::abs(norvald::fracaoDoDia(as(3, 0)) - 0.125) < 1e-9);
  TEST_CHECK(norvald::fracaoDoDia(as(0, 0)) == 0.0);
  // avisos
  {
    const auto r = norvald::resumoAvisos(3, "O motor terminou a leitura do Exemplo");
    TEST_CHECK(r.numero == "3" && r.legenda == "novos" && r.ultimo == "O motor terminou a leitura do Exemplo");
    TEST_CHECK(norvald::resumoAvisos(1, "x").legenda == "novo");
    const auto vazio = norvald::resumoAvisos(0, "");
    TEST_CHECK(vazio.numero == "0" && vazio.ultimo == "Tudo em dia");
    TEST_CHECK(norvald::resumoAvisos(-2, "").numero == "0");
  }
  // capa: só arquivo local
  TEST_CHECK(norvald::ilha::caminhoDaCapa("file:///tmp/capa.jpg") == "/tmp/capa.jpg");
  TEST_CHECK(norvald::ilha::caminhoDaCapa("https://exemplo/capa.jpg").empty());
  TEST_CHECK(norvald::ilha::caminhoDaCapa("").empty());
  // a largura dos três cartões fecha com margem e vãos: 780 − 24 − 16 = 740
  {
    const auto l = norvald::ilha::largurasDosCartoes();
    TEST_CHECK(std::abs(l[0] + l[1] + l[2] - 740.0F) < 1e-3F);
    TEST_CHECK(l[0] > l[1] && l[1] > l[2]);
    TEST_CHECK(std::abs(l[0] / l[2] - 1.2F) < 1e-4F);
  }
  // alturas: com a faixa da hora (e o respiro de 10 até os cartões, 22/12) o painel tem 210; sem ela, 156
  TEST_CHECK(norvald::ilha::alturaDoPainel(true) == 210.0F);
  TEST_CHECK(norvald::ilha::alturaDoPainel(false) == 156.0F);
  TEST_CHECK(norvald::ilha::alturaDosCartoes(true) + norvald::ilha::kAlturaCabeca + norvald::ilha::kMargem == 210.0F);
  TEST_CHECK(norvald::ilha::alturaDosCartoes(false) + 2.0F * norvald::ilha::kMargem == 156.0F);
  return 0;
}
