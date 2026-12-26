// 21/12/2026 (v4, U2): o que os cartões da ilha dizem (Próximo, Avisos) e a divisão da largura entre eles.
#include "shell/norvald/ilha_medidas.h"
#include "shell/norvald/estado_secretaria.h"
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

  // a roda que anda junto do clique não vira a página; a de verdade, depois, vira
  TEST_CHECK(!norvald::ilha::rodaVale(0));
  TEST_CHECK(!norvald::ilha::rodaVale(699));
  TEST_CHECK(norvald::ilha::rodaVale(700));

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
  // 25/12 (contrato mudou de propósito, ele: "uma por vez"): cada página tem o seu tamanho e cabe na superfície
  {
    using namespace norvald::ilha;
    for (const auto p : {Pagina::Secretaria, Pagina::Aviso, Pagina::Tocando, Pagina::Proximo, Pagina::Foco}) {
      for (const bool acoes : {false, true}) {
        const auto t = tamanhoDaPagina(p, acoes);
        TEST_CHECK(t.largura <= kMaior.largura && t.altura <= kMaior.altura);
        TEST_CHECK(t.largura >= kLarguraPilula && t.altura > kTopoPagina);
      }
    }
    // 26/12: abre no aviso; na Secretária só se ela chama; trabalhando, ela é a última escolha
    TEST_CHECK(vezDeAbrir(Pagina::Aviso, true) < vezDeAbrir(Pagina::Secretaria, true));
    TEST_CHECK(vezDeAbrir(Pagina::Secretaria, true) < vezDeAbrir(Pagina::Tocando, true));
    TEST_CHECK(vezDeAbrir(Pagina::Secretaria, false) > vezDeAbrir(Pagina::Foco, false));
    TEST_CHECK(tamanhoDaPagina(Pagina::Aviso, true).altura > tamanhoDaPagina(Pagina::Aviso).altura);
    const auto m = entre({100.0F, 50.0F}, {200.0F, 150.0F}, 0.5F);
    TEST_CHECK(m.largura == 150.0F && m.altura == 100.0F);
    TEST_CHECK(opacidadeDaPagina(0.0F) == 1.0F && opacidadeDaPagina(1.0F) == 0.0F && opacidadeDaPagina(-1.0F) == 0.0F);
  }
  // o que a Secretária conta
  {
    using norvald::EstadoDela;
    const auto f = norvald::lerFichaSecretaria(R"({"estado":"espera","titulo":"Mandar notas para fora?","detalhe":"x","pid":7})");
    TEST_CHECK(f.estado == EstadoDela::Espera && f.chama() && f.titulo == "Mandar notas para fora?" && f.pid == 7);
    TEST_CHECK(!norvald::lerFichaSecretaria(R"({"estado":"trabalhando"})").chama());
    for (const char* ruim : {"", "{", "[]", R"({"estado":3,"titulo":[],"pid":"a"})"}) {
      TEST_CHECK(norvald::lerFichaSecretaria(ruim) == norvald::FichaSecretaria{});
    }
  }
  // a página Próximo
  {
    using namespace std::chrono;
    const auto ev = [&](const char* titulo, system_clock::time_point inicio, int min) {
      CalendarEvent x;
      x.title = titulo;
      x.start = inicio;
      x.end = inicio + minutes(min);
      return x;
    };
    TEST_CHECK(!norvald::fichaProximo({}, as(9, 0)).ha);
    const std::vector<CalendarEvent> v{ev("Filme", as(21, 0), 90), ev("Aula", as(18, 35), 60)};
    const auto f = norvald::fichaProximo(v, as(18, 20));
    TEST_CHECK(f.ha && f.titulo == "Aula" && f.numero == "15" && f.unidade == "min");
    TEST_CHECK(f.horario == "Das 18:35 às 19:35" && f.depois == "Depois, às 21:00, Filme");
    TEST_CHECK(std::abs(f.fracaoDaHora - 0.25F) < 1e-6F);
    const auto longe = norvald::fichaProximo(v, as(9, 35));
    TEST_CHECK(longe.numero == "9" && longe.unidade == "h" && longe.fracaoDaHora == 0.0F);
    const auto andando = norvald::fichaProximo(v, as(19, 5));
    TEST_CHECK(andando.titulo == "Aula" && andando.numero == "30" && andando.unidade == "min p/ fim");
    TEST_CHECK(norvald::fichaProximo(v, as(20, 0)).titulo == "Filme");
  }
  // 22/12: as setas da agenda param só em dia com compromisso, pulam o recusado e atravessam o ano
  {
    const auto em = [](int ano, int mes, int dia, int hora) {
      std::tm l{};
      l.tm_year = ano - 1900;
      l.tm_mon = mes - 1;
      l.tm_mday = dia;
      l.tm_hour = hora;
      l.tm_isdst = -1;
      return std::chrono::system_clock::from_time_t(std::mktime(&l));
    };
    const auto evento = [&](const char* titulo, std::chrono::system_clock::time_point inicio) {
      CalendarEvent ev;
      ev.title = titulo;
      ev.start = inicio;
      ev.end = inicio + std::chrono::hours(1);
      return ev;
    };
    using namespace std::chrono;
    std::vector<CalendarEvent> v{evento("tarde", em(2026, 12, 22, 15)), evento("manhã", em(2026, 12, 22, 9)),
                                 evento("dia todo", em(2026, 12, 22, 0)), evento("recusado", em(2026, 12, 23, 9)),
                                 evento("janeiro", em(2027, 1, 4, 23)), evento("antes", em(2026, 12, 18, 9))};
    v[2].allDay = true;
    v[3].declined = true;
    const year_month_day dia22{2026y / 12 / 22}, dia23{2026y / 12 / 23}, jan4{2027y / 1 / 4}, dia18{2026y / 12 / 18};
    const auto lista = norvald::compromissosDoDia(v, dia22);
    TEST_CHECK(lista.size() == 3);
    TEST_CHECK(lista[0]->title == "dia todo" && lista[1]->title == "manhã" && lista[2]->title == "tarde");
    TEST_CHECK(norvald::compromissosDoDia(v, dia23).empty());
    TEST_CHECK(norvald::diaVizinhoComCompromisso(v, dia22, 1) == jan4);
    TEST_CHECK(norvald::diaVizinhoComCompromisso(v, dia22, -1) == dia18);
    TEST_CHECK(norvald::diaVizinhoComCompromisso(v, dia23, -1) == dia22); // partindo de um dia vazio
    TEST_CHECK(!norvald::diaVizinhoComCompromisso(v, jan4, 1).has_value());
    TEST_CHECK(!norvald::diaVizinhoComCompromisso(v, dia18, -1).has_value());
  }
  // 22/12: bateria só quando acaba; chuva só com chuva
  TEST_CHECK(norvald::bateriaPedeAtencao(true, 20.0) && !norvald::bateriaPedeAtencao(true, 21.0));
  TEST_CHECK(!norvald::bateriaPedeAtencao(false, 0.0));
  TEST_CHECK(norvald::codigoDeChuva(61) && norvald::codigoDeChuva(80) && norvald::codigoDeChuva(95));
  TEST_CHECK(!norvald::codigoDeChuva(3) && !norvald::codigoDeChuva(45) && !norvald::codigoDeChuva(73));
  return 0;
}
