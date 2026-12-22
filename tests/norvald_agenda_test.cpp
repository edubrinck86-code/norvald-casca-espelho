// Norvald OS: a lógica da Agenda, sem tela e sem rede (datas, grade, frase, corpos para o Google, desfazer, origem).

#include "shell/norvald/agenda_cor.h"
#include "shell/norvald/agenda_fonte_demo.h"
#include "shell/norvald/agenda_frase.h"
#include "shell/norvald/agenda_geometria.h"
#include "shell/norvald/agenda_google_json.h"
#include "shell/norvald/agenda_origens.h"
#include "shell/norvald/agenda_servico.h"
#include "shell/norvald/agenda_tempo.h"
#include "test_check.h"

#include <algorithm>
#include <chrono>
#include <vector>

namespace ag = norvald::agenda;
using std::chrono::days;
using std::chrono::hours;

int main() {
  const ag::Fuso sp = std::chrono::locate_zone("America/Sao_Paulo");
  const ag::Fuso ny = std::chrono::locate_zone("America/New_York");
  const ag::Dia seg = ag::dia(2026, 12, 21); // segunda

  // semana que começa no domingo e atravessa mês, ano e horário de verão
  TEST_CHECK(ag::diaDaSemana(seg) == 1);
  TEST_CHECK(ag::inicioDaSemana(seg) == ag::dia(2026, 12, 20));
  TEST_CHECK(ag::inicioDaSemana(ag::dia(2027, 1, 1)) == ag::dia(2026, 12, 27));
  TEST_CHECK(ag::inicioDaGradeDoMes(seg) == ag::dia(2026, 11, 29));
  TEST_CHECK(ag::somarMeses(ag::dia(2027, 1, 31), 1) == ag::dia(2027, 2, 28));
  {
    // Nova York, 8/3/2026: às 2h o relógio pula para as 3h
    const ag::Dia salto = ag::dia(2026, 3, 8);
    const auto antes = ag::paraInstante(ny, salto - days(1), 12 * 60);
    const auto depois = ag::paraInstante(ny, salto + days(1), 12 * 60);
    TEST_CHECK(depois - antes == hours(47));
    TEST_CHECK(ag::paraLocal(ny, ag::paraInstante(ny, salto, 2 * 60 + 30)).minuto == 3 * 60);
    TEST_CHECK(ag::paraLocal(ny, depois).minuto == 12 * 60);
    TEST_CHECK(ag::rfc3339(ny, antes).ends_with("-05:00"));
    TEST_CHECK(ag::rfc3339(ny, depois).ends_with("-04:00"));
  }
  TEST_CHECK(ag::rfc3339(sp, ag::paraInstante(sp, seg, 15 * 60)) == "2026-12-21T15:00:00-03:00");

  // eventos simultâneos lado a lado
  {
    const std::vector<ag::Trecho> t{{540, 600}, {570, 630}, {700, 760}};
    const auto c = ag::colunasSimultaneas(t);
    TEST_CHECK(c[0].total == 2 && c[1].total == 2 && c[0].coluna != c[1].coluna);
    TEST_CHECK(c[2].total == 1 && c[2].coluna == 0);
  }
  // hora ↔ pixel e arrasto de 15 em 15
  TEST_CHECK(ag::yDoMinuto(90, 46.0F) == 69.0F);
  TEST_CHECK(ag::minutoDoY(69.0F, 46.0F) == 90);
  TEST_CHECK(ag::minutoDoY(-10.0F, 46.0F) == 0);
  TEST_CHECK(ag::arredondar(97) == 90 && ag::arredondar(98) == 105);
  {
    // para cima, a célula apertada (10:00 a 10:15) continua dentro
    const auto criar = ag::arrastoCriar(600, 541);
    TEST_CHECK(criar.inicio == 540 && criar.fim == 615);
    const auto mover = ag::arrastoMover({540, 600}, 37);
    TEST_CHECK(mover.inicio == 570 && mover.fim == 630);
    TEST_CHECK(ag::arrastoMover({1380, 1440}, 300).fim == 1440);
    TEST_CHECK(ag::arrastoEsticar({540, 600}, -500).fim == 555);
  }

  // frase em pt-BR
  {
    const auto f = ag::lerFrase("reunião amanhã 15h às 16h", seg);
    TEST_CHECK(f.titulo == "reunião");
    TEST_CHECK(f.dia == seg + days(1));
    TEST_CHECK(f.inicio == 15 * 60 && f.fim == 16 * 60);
    const auto g = ag::lerFrase("dentista sexta 9h30", seg);
    TEST_CHECK(g.titulo == "dentista" && g.dia == ag::dia(2026, 12, 25) && g.inicio == 570 && g.fim == 630);
    const auto h = ag::lerFrase("viagem 05/01", seg);
    TEST_CHECK(h.titulo == "viagem" && h.dia == ag::dia(2027, 1, 5) && !h.inicio);
    const auto o = ag::lerFrase("revisar norvald://Exemplo/a-b.pdf#2:1?v=1&t=Prazo amanhã", seg);
    TEST_CHECK(o.origem == "norvald://Exemplo/a-b.pdf#2:1?v=1&t=Prazo");
    TEST_CHECK(o.titulo == "revisar");
  }

  // o que vai ao Google: sem convidados, sem convite e sem o link de origem
  {
    ag::Rascunho r;
    r.agendaId = "a";
    r.titulo = "Reunião";
    r.inicio = ag::paraInstante(sp, seg, 15 * 60);
    r.fim = r.inicio + hours(1);
    r.origem = "norvald://exemplo/segredo.pdf";
    const auto j = ag::corpoDeCriar(r, sp);
    TEST_CHECK(j.value("summary", "") == "Reunião");
    TEST_CHECK(j["start"].value("dateTime", "") == "2026-12-21T15:00:00-03:00");
    TEST_CHECK(j["start"].value("timeZone", "") == "America/Sao_Paulo");
    TEST_CHECK(!j.contains("attendees"));
    TEST_CHECK(j.dump().find("norvald") == std::string::npos);

    ag::Rascunho d = r;
    TEST_CHECK(ag::corpoDeAlterar(r, d, sp).empty());
    d.origem = "norvald://exemplo/outro.pdf";
    TEST_CHECK(ag::corpoDeAlterar(r, d, sp).empty());
    d.titulo = "Outra";
    const auto m = ag::corpoDeAlterar(r, d, sp);
    TEST_CHECK(m.contains("summary") && !m.contains("start") && m.dump().find("norvald") == std::string::npos);

    ag::Rascunho dia = r;
    dia.diaInteiro = true;
    dia.inicio = ag::paraInstante(sp, seg, 0);
    dia.fim = ag::paraInstante(sp, seg + days(1), 0);
    const auto k = ag::corpoDeCriar(dia, sp);
    TEST_CHECK(k["start"].value("date", "") == "2026-12-21" && k["end"].value("date", "") == "2026-12-22");

    // série: mudar a hora de uma vez muda a primeira; mudar o dia só vale para "este"
    ag::Rascunho hora = r;
    hora.inicio += hours(1);
    hora.fim += hours(1);
    TEST_CHECK(ag::serieAceita(r, hora, sp));
    const auto mestre = ag::corpoDeCriar(
        [&] {
          auto p = r;
          p.inicio -= days(28);
          p.fim -= days(28);
          return p;
        }(),
        sp
    );
    const auto s = ag::corpoDaSerie(mestre, r, hora, sp);
    TEST_CHECK(s.has_value());
    TEST_CHECK((*s)["start"].value("dateTime", "").starts_with("2026-11-23T16:00"));
    ag::Rascunho outroDia = r;
    outroDia.inicio += days(1);
    outroDia.fim += days(1);
    TEST_CHECK(!ag::serieAceita(r, outroDia, sp));
  }
  TEST_CHECK(ag::urlDosEventos("a@b").find("sendUpdates=none") != std::string::npos);
  TEST_CHECK(ag::urlDoEvento("a", "e").find("sendUpdates=none") != std::string::npos);
  TEST_CHECK(ag::urlDeMover("a", "e", "b").find("sendUpdates=none") != std::string::npos);

  // cor de agenda legível sobre o fundo
  {
    const Color fundo{0.07F, 0.1F, 0.09F, 1.0F};
    TEST_CHECK(ag::contraste(ag::comContraste({0.05F, 0.05F, 0.2F, 1.0F}, fundo, 2.2), fundo) >= 2.2);
  }

  // origem: só norvald://, como veio, e sobrevive a gravar e ler
  {
    ag::Origens o;
    std::string gravado;
    o.aoGravar([&](const std::string& j) { gravado = j; });
    o.guardar("1", "https://exemplo.invalid");
    TEST_CHECK(o.de("1") == nullptr);
    const std::string link = "norvald://exemplo/a b.pdf#1:2?v=3&t=x%20y";
    o.guardar("1", link);
    ag::Origens outra;
    outra.carregar(gravado);
    TEST_CHECK(outra.de("1") != nullptr && *outra.de("1") == link);
  }

  // criar prende a origem ao id; apagar some na hora, desfaz, e só depois vai à fonte
  {
    ag::Servico servico(std::make_unique<ag::FonteDemo>(sp, seg), sp);
    const auto contar = [&] { return servico.entre(seg - days(40), seg + days(40)).size(); };
    const auto antes = contar();
    ag::Rascunho r;
    r.agendaId = "pes";
    r.titulo = "Com origem";
    r.inicio = ag::paraInstante(sp, seg, 8 * 60);
    r.fim = r.inicio + hours(1);
    r.origem = "norvald://exemplo/b.pdf";
    servico.criar(r);
    TEST_CHECK(contar() == antes + 1);
    const auto acharNovo = [&] {
      for (const auto& e : servico.entre(seg, seg)) {
        if (e.titulo == "Com origem") {
          return e;
        }
      }
      return ag::Evento{};
    };
    const auto novo = acharNovo();
    TEST_CHECK(!novo.id.empty() && novo.origem == r.origem);
    ag::Rascunho mudado = ag::rascunhoDe(novo);
    mudado.titulo = "Com origem";
    mudado.inicio += hours(2);
    mudado.fim += hours(2);
    servico.fonte().alterar(novo, mudado, ag::Alcance::SoEste);
    TEST_CHECK(acharNovo().origem == r.origem);

    servico.apagar(acharNovo(), ag::Alcance::SoEste);
    TEST_CHECK(servico.apagando() && contar() == antes);
    TEST_CHECK(servico.desfazer());
    TEST_CHECK(contar() == antes + 1);
    servico.apagar(acharNovo(), ag::Alcance::SoEste);
    servico.confirmarApagar();
    TEST_CHECK(!servico.apagando() && contar() == antes);
    TEST_CHECK(!servico.desfazer());

    servico.esconder("pes", true);
    const auto visiveis = servico.entre(seg - days(40), seg + days(40));
    TEST_CHECK(std::ranges::none_of(visiveis, [](const ag::Evento& e) { return e.agendaId == "pes"; }));
  }
  return 0;
}
