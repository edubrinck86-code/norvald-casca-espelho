#include "shell/norvald/agenda_fonte_demo.h"

#include <algorithm>
#include <format>

namespace norvald::agenda {

  using std::chrono::days;

  FonteDemo::FonteDemo(Fuso fuso, Dia hoje) : m_fuso(fuso) {
    m_agendas = {
        {"pes", "Pessoal", "#b5673f", true},  {"tra", "Trabalho", "#4f7a45", true},
        {"est", "Estudos", "#4f6a8f", true},  {"sau", "Saúde", "#8a3a5c", true},
        {"fer", "Feriados", "#2f7f7a", false},
    };
    const Dia semana = inicioDaSemana(hoje);
    const auto novo = [&](const char* agenda, const char* titulo, Dia d, int ini, int fim,
                          const char* local = "") -> Evento& {
      Evento e;
      e.id = std::format("demo-{}", ++m_proximo);
      e.agendaId = agenda;
      e.titulo = titulo;
      e.local = local;
      e.inicio = paraInstante(m_fuso, d, ini);
      e.fim = paraInstante(m_fuso, d, fim);
      vestir(e);
      return m_eventos.emplace_back(std::move(e));
    };
    const auto inteiro = [&](const char* agenda, const char* titulo, Dia d, int quantos) {
      Evento& e = novo(agenda, titulo, d, 0, 0);
      e.diaInteiro = true;
      e.fim = paraInstante(m_fuso, d + days(quantos), 0);
    };
    constexpr auto h = [](int hora, int min = 0) { return hora * 60 + min; };

    // academia: seg, qua e sex (evento que se repete)
    for (int s = -4; s <= 8; ++s) {
      for (const int dds : {1, 3, 5}) {
        Evento& e = novo("pes", "Academia", semana + days(s * 7 + dds), h(7), h(8));
        e.serieId = "demo-academia";
      }
    }
    novo("est", "Escrita: capítulo 2", semana + days(1), h(10), h(12));
    novo("pes", "Ligação: contador", semana + days(2), h(14), h(14, 30));
    novo("tra", "Revisão do projeto", semana + days(3), h(9), h(10), "Sala 2").origem =
        "norvald://exemplo/relatorio.pdf#3:1?v=1&t=prazo";
    {
      Evento& e = novo("pes", "Reunião: reforma", semana + days(3), h(15), h(16));
      e.descricao = "Fechar fornecedor e prazo da pintura.";
      e.reuniao = "https://meet.google.com/abc-defg-hij";
      e.convidados = {{"Pessoa A", "accepted", "a@exemplo.com"}, {"Pessoa B", "tentative", ""}, {"Pessoa C", "needsAction", ""}};
    }
    novo("pes", "Retorno do banco", semana + days(3), h(15, 30), h(16, 30), "Telefone");
    novo("sau", "Dentista", semana + days(4), h(9, 30), h(10, 30), "Clínica do centro");
    novo("est", "Revisão final do capítulo", semana + days(4), h(13), h(14));
    novo("tra", "Ensaio da apresentação", semana + days(5), h(14), h(15, 30))
        .descricao = "Passar os slides uma vez, com relógio.";
    novo("pes", "Feira", semana + days(6), h(10), h(11));
    novo("est", "Escrita: capítulo 3", semana + days(8), h(10), h(11, 30));
    novo("pes", "Vistoria do apartamento", semana + days(10), h(16), h(17), "Imobiliária");
    novo("pes", "Confraternização", semana + days(12), h(19), h(22), "Casa de amigos");
    novo("tra", "Planejamento do mês", semana + days(15), h(10), h(11));
    novo("tra", "Entrega do relatório", semana - days(5), h(11), h(12));

    inteiro("pes", "Aniversário da colega", semana + days(2), 1);
    inteiro("tra", "Congresso", semana + days(4), 3);
    inteiro("fer", "Feriado de exemplo", semana + days(18), 1);
    inteiro("pes", "Vence a fatura", semana + days(9), 1);
    for (auto& e : m_eventos) {
      e.editavel = e.agendaId != "fer";
    }
  }

  void FonteDemo::vestir(Evento& e) const {
    for (const auto& a : m_agendas) {
      if (a.id == e.agendaId) {
        e.agendaNome = a.nome;
        e.cor = a.cor;
      }
    }
  }

  void FonteDemo::criar(const Rascunho& r, Criado aoCriar) {
    Evento e;
    e.id = std::format("demo-{}", ++m_proximo);
    e.agendaId = r.agendaId;
    e.titulo = r.titulo;
    e.local = r.local;
    e.descricao = r.descricao;
    e.inicio = r.inicio;
    e.fim = r.fim;
    e.diaInteiro = r.diaInteiro;
    e.editavel = true;
    vestir(e);
    const std::string id = e.id;
    m_eventos.push_back(std::move(e));
    if (aoCriar) {
      aoCriar(id);
    }
    avisar();
  }

  void FonteDemo::alterar(const Evento& antes, const Rascunho& depois, Alcance alcance) {
    const auto aplicar = [&](Evento& e, Instante inicio, Instante fim) {
      e.agendaId = depois.agendaId;
      e.titulo = depois.titulo;
      e.local = depois.local;
      e.descricao = depois.descricao;
      e.inicio = inicio;
      e.fim = fim;
      e.diaInteiro = depois.diaInteiro;
      vestir(e);
    };
    for (auto& e : m_eventos) {
      if (alcance == Alcance::Todos && !antes.serieId.empty() && e.serieId == antes.serieId) {
        const auto d = paraLocal(m_fuso, e.inicio).dia;
        const Instante ini = paraInstante(m_fuso, d, paraLocal(m_fuso, depois.inicio).minuto);
        aplicar(e, ini, ini + (depois.fim - depois.inicio));
      } else if (e.id == antes.id) {
        aplicar(e, depois.inicio, depois.fim);
      }
    }
    avisar();
  }

  void FonteDemo::apagar(const Evento& alvo, Alcance alcance) {
    std::erase_if(m_eventos, [&](const Evento& e) {
      return e.id == alvo.id || (alcance == Alcance::Todos && !alvo.serieId.empty() && e.serieId == alvo.serieId);
    });
    avisar();
  }

} // namespace norvald::agenda
