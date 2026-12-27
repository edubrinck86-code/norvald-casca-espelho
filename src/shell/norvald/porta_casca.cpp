#include "shell/norvald/porta_casca.h"

#include "shell/norvald/agenda_frase.h"
#include "shell/norvald/tarefas_frase.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>

namespace norvald::porta {

  namespace {
    namespace ag = norvald::agenda;
    using nlohmann::json;

    // o pedido não deu certo, já na frase que se mostra
    struct Recusa : std::runtime_error {
      using std::runtime_error::runtime_error;
    };

    bool tem(const json& p, const char* k) { return p.contains(k); }

    std::string texto(const json& p, const char* k) {
      if (!tem(p, k)) {
        return {};
      }
      if (!p[k].is_string()) {
        throw Recusa(std::string("O campo ") + k + " precisa ser texto.");
      }
      return p[k].get<std::string>();
    }

    std::string obrigatorio(const json& p, const char* k) {
      auto v = texto(p, k);
      if (v.find_first_not_of(" \t\n") == std::string::npos) {
        throw Recusa(std::string("Faltou: ") + k + ".");
      }
      return v;
    }

    json eventoEmJson(const ag::Evento& e, ag::Fuso fuso, bool detalhes = false) {
      const auto a = ag::paraLocal(fuso, e.inicio);
      const auto b = ag::paraLocal(fuso, e.fim);
      const auto dias = ag::diasDoEvento(e, fuso);
      json j{{"id", e.id}, {"titulo", e.titulo}, {"dia", ag::isoData(dias.primeiro)}, {"ate_dia", ag::isoData(dias.ultimo)},
             {"dia_inteiro", e.diaInteiro}, {"local", e.local}, {"agenda", e.agendaNome}, {"repete", !e.serieId.empty()},
             {"convidados", e.convidados.size()}, {"da_para_mudar", e.editavel}};
      if (!e.diaInteiro) {
        j["inicio"] = ag::horaCheia(a.minuto);
        j["fim"] = ag::horaCheia(b.minuto);
      }
      if (detalhes) { // 26/12: só o app Pessoas pede; a porta das IAs não tem como pedir
        j["descricao"] = e.descricao;
        j["reuniao"] = e.reuniao;
        auto gente = json::array();
        for (const auto& c : e.convidados) {
          gente.push_back(c.email.empty() ? c.nome : c.nome + " <" + c.email + ">");
        }
        j["quem_vai"] = std::move(gente);
      }
      return j;
    }

    json tarefaEmJson(const Tarefa& t) {
      return {{"id", t.id}, {"titulo", t.titulo}, {"notas", t.notas}, {"dia", t.vence}, {"feita", t.feita}, {"lista", t.lista}, {"subtarefa", !t.pai.empty()}};
    }

    void agendaPronta(const ag::Servico* s) {
      using E = ag::Fonte::Estado;
      const auto e = s != nullptr ? s->fonte().estado() : E::SemConta;
      if (e == E::SemConta) {
        throw Recusa("A Agenda está sem conta.");
      }
      if (e == E::Carregando) {
        throw Recusa("A Agenda ainda está carregando.");
      }
    }

    ag::Dia diaDe(const json& p, const char* k, ag::Dia padrao, ag::Dia hoje) {
      const auto v = texto(p, k);
      if (v.empty()) {
        return padrao;
      }
      if (const auto d = ag::deIsoData(v)) {
        return *d;
      }
      const auto f = ag::lerFrase(v, hoje);
      if (!f.dia || !f.titulo.empty()) {
        throw Recusa("Não entendi o dia: " + v);
      }
      return *f.dia;
    }

    // "quinta 15h às 16h30": o que sobrar sem ser data nem hora é recusado, para não marcar no palpite
    ag::Frase quandoDe(const std::string& v, ag::Dia hoje) {
      auto f = ag::lerFrase(v, hoje);
      if (!f.titulo.empty() || (!f.dia && !f.inicio)) {
        throw Recusa("Não entendi quando: " + v);
      }
      return f;
    }

    void porQuando(ag::Rascunho& r, const ag::Frase& f, ag::Dia dia, int duracao, ag::Fuso fuso) {
      if (!f.inicio) {
        r.diaInteiro = true;
        r.inicio = ag::paraInstante(fuso, dia, 0);
        r.fim = ag::paraInstante(fuso, dia + std::chrono::days(1), 0);
        return;
      }
      r.diaInteiro = false;
      const int fim = f.fim.value_or(*f.inicio + duracao);
      r.inicio = ag::paraInstante(fuso, dia, *f.inicio);
      r.fim = ag::paraInstante(fuso, dia + std::chrono::days(fim / 1440), fim % 1440);
    }

    ag::Evento achar(const ag::Servico& s, const std::string& id) {
      const auto lista = s.fonte().eventos();
      const auto it = std::ranges::find(lista, id, &ag::Evento::id);
      if (it == lista.end()) {
        throw Recusa("Não achei esse compromisso.");
      }
      if (!it->editavel) {
        throw Recusa("Esse compromisso não dá para mudar por aqui.");
      }
      return *it;
    }

    json agendaVer(const json& p, const ag::Servico& s, ag::Dia hoje) {
      const auto de = diaDe(p, "de", hoje, hoje);
      const auto ate = diaDe(p, "ate", de, hoje);
      if (ate < de) {
        throw Recusa("O período termina antes de começar.");
      }
      // o serviço lê um ano para cada lado (calendar_service.cpp); além disso, vazio não quer dizer livre
      constexpr std::chrono::days kLido{364};
      if (de < hoje - kLido || ate > hoje + kLido) {
        throw Recusa("A Agenda daqui só alcança um ano para trás e um para a frente.");
      }
      const bool detalhes = p.value("detalhes", json(false)) == json(true);
      json lista = json::array();
      for (const auto& e : s.entre(de, ate)) {
        lista.push_back(eventoEmJson(e, s.fuso(), detalhes));
      }
      // sem internet mostra o que já estava aqui, e diz isso
      return {{"de", ag::isoData(de)}, {"ate", ag::isoData(ate)}, {"compromissos", std::move(lista)}, {"falha", s.fonte().erro()},
              {"em_dia", s.fonte().estado() == ag::Fonte::Estado::Pronto}};
    }

    json agendaCriar(const json& p, ag::Servico& s, ag::Dia hoje) {
      ag::Rascunho r;
      r.titulo = obrigatorio(p, "titulo");
      const auto f = quandoDe(obrigatorio(p, "quando"), hoje);
      if (!f.dia) {
        throw Recusa("Em que dia?");
      }
      porQuando(r, f, *f.dia, 60, s.fuso());
      r.local = texto(p, "local");
      r.descricao = texto(p, "descricao");
      const auto nome = tarefas::semAcento(texto(p, "agenda"));
      for (const auto& a : s.fonte().agendas()) {
        if (a.editavel && !s.escondida(a.id) && (nome.empty() || tarefas::semAcento(a.nome) == nome)) {
          r.agendaId = a.id;
          break;
        }
      }
      if (r.agendaId.empty()) {
        throw Recusa(nome.empty() ? "Não há agenda onde eu possa criar." : "Não achei essa agenda.");
      }
      s.fonte().esquecerErro();
      s.criar(r);
      return {{"dia", ag::isoData(*f.dia)}, {"titulo", r.titulo}, {"dia_inteiro", r.diaInteiro}};
    }

    json agendaMudar(const json& p, ag::Servico& s, ag::Dia hoje) {
      const auto e = achar(s, obrigatorio(p, "id"));
      auto r = ag::rascunhoDe(e);
      if (tem(p, "titulo")) r.titulo = obrigatorio(p, "titulo");
      if (tem(p, "local")) r.local = texto(p, "local");
      if (tem(p, "descricao")) r.descricao = texto(p, "descricao");
      if (tem(p, "quando")) {
        auto f = quandoDe(obrigatorio(p, "quando"), hoje);
        const auto a = ag::paraLocal(s.fuso(), e.inicio);
        const auto duracao = std::chrono::duration_cast<std::chrono::minutes>(e.fim - e.inicio);
        const auto dia = f.dia.value_or(a.dia);
        if (!f.inicio && e.diaInteiro) { // viagem de três dias continua com três dias
          const auto d = ag::diasDoEvento(e, s.fuso());
          r.inicio = ag::paraInstante(s.fuso(), dia, 0);
          r.fim = ag::paraInstante(s.fuso(), dia + (d.ultimo - d.primeiro) + std::chrono::days(1), 0);
        } else {
          if (!f.inicio) f.inicio = a.minuto; // "passa pra sexta" não mexe na hora
          if (f.fimSuposto) f.fim.reset(); // "muda pras 9h" não mexe na duração
          porQuando(r, f, dia, e.diaInteiro ? 60 : static_cast<int>(duracao.count()), s.fuso());
        }
      }
      const auto serie = texto(p, "serie") == "todos";
      s.fonte().esquecerErro();
      s.fonte().alterar(e, r, serie ? ag::Alcance::Todos : ag::Alcance::SoEste);
      return {{"id", e.id}, {"titulo", r.titulo}, {"dia", ag::isoData(ag::paraLocal(s.fuso(), r.inicio).dia)}};
    }

    std::string venceDe(const std::string& v, ag::Dia hoje, const std::vector<ListaDeTarefas>& listas) {
      const auto f = tarefas::lerFrase(v, ag::isoData(hoje), listas);
      if (f.data.empty() || !f.titulo.empty()) {
        throw Recusa("Não entendi o dia: " + v);
      }
      return f.data;
    }

    const Tarefa& achar(const FonteDeTarefas& t, const std::string& id) {
      const auto it = std::ranges::find(t.tarefas, id, &Tarefa::id);
      if (id.empty() || it == t.tarefas.end()) {
        throw Recusa("Não achei essa tarefa.");
      }
      return *it;
    }

    json tarefasVer(const FonteDeTarefas& t) {
      json lista = json::array();
      for (const auto& x : t.tarefas) {
        lista.push_back(tarefaEmJson(x));
      }
      json nomes = json::array();
      for (const auto& l : t.listas) {
        nomes.push_back(l.nome);
      }
      return {{"tarefas", std::move(lista)}, {"listas", std::move(nomes)}, {"falha", t.falha}};
    }

    json tarefasCriar(const json& p, const FonteDeTarefas& t, ag::Dia hoje) {
      const auto titulo = obrigatorio(p, "titulo");
      const auto quando = texto(p, "quando");
      const auto vence = quando.empty() ? std::string{} : venceDe(quando, hoje, t.listas);
      const auto nome = tarefas::semAcento(texto(p, "lista"));
      const auto it = std::ranges::find_if(t.listas, [&](const ListaDeTarefas& l) {
        return !l.id.empty() && (nome.empty() || tarefas::semAcento(l.nome) == nome);
      });
      if (it == t.listas.end()) {
        throw Recusa("Não achei essa lista de tarefas.");
      }
      t.criar(it->id, titulo, texto(p, "notas"), vence);
      return {{"titulo", titulo}, {"dia", vence}, {"lista", it->nome}};
    }

    json tarefasMudar(const json& p, const FonteDeTarefas& t, ag::Dia hoje) {
      const auto& x = achar(t, obrigatorio(p, "id"));
      tarefas::api::Edicao e;
      if (tem(p, "titulo")) e.titulo = obrigatorio(p, "titulo");
      if (tem(p, "notas")) e.notas = texto(p, "notas");
      if (tem(p, "quando")) {
        const auto v = texto(p, "quando");
        e.vence = v.empty() ? std::string{} : venceDe(v, hoje, t.listas); // "" tira a data
      }
      if (!e.titulo && !e.notas && !e.vence) {
        throw Recusa("Mudar o quê?");
      }
      const json r{{"id", x.id}, {"titulo", e.titulo.value_or(x.titulo)}, {"dia", e.vence.value_or(x.vence)}};
      t.editar(x.listaId, x.id, e);
      return r;
    }

    json tarefasConcluir(const json& p, const FonteDeTarefas& t) {
      const auto& x = achar(t, obrigatorio(p, "id"));
      const bool feita = texto(p, "feita") != "nao";
      const json r{{"id", x.id}, {"titulo", x.titulo}, {"feita", feita}};
      t.concluir(x.listaId, x.id, feita);
      return r;
    }
  } // namespace

  std::string atender(std::string_view pedido, ag::Servico* agenda, const FonteDeTarefas& t, ag::Dia hoje) {
    json r;
    try {
      const auto p = json::parse(pedido, nullptr, false);
      if (!p.is_object()) {
        throw Recusa("Pedido ilegível.");
      }
      const auto botao = texto(p, "botao");
      if (botao.starts_with("agenda_")) {
        agendaPronta(agenda);
        if (botao == "agenda_ver") r = agendaVer(p, *agenda, hoje);
        if (botao == "agenda_criar") r = agendaCriar(p, *agenda, hoje);
        if (botao == "agenda_mudar") r = agendaMudar(p, *agenda, hoje);
      } else if (botao.starts_with("tarefas_")) {
        if (!t.pronta) {
          throw Recusa("As Tarefas ainda não foram lidas do Google.");
        }
        if (botao == "tarefas_ver") r = tarefasVer(t);
        if (botao == "tarefas_criar") r = tarefasCriar(p, t, hoje);
        if (botao == "tarefas_mudar") r = tarefasMudar(p, t, hoje);
        if (botao == "tarefas_concluir") r = tarefasConcluir(p, t);
      }
      if (r.is_null()) {
        throw Recusa("Não existe esse botão.");
      }
      r["certo"] = true;
    } catch (const Recusa& e) {
      r = {{"certo", false}, {"erro", e.what()}};
    }
    // texto de fora com byte inválido não derruba a resposta
    return r.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
  }

} // namespace norvald::porta
