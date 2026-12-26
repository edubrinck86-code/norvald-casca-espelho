#include "shell/norvald/agenda_fonte_google.h"

#include "calendar/calendar_service.h"
#include "shell/norvald/agenda_google_json.h"

#include <algorithm>
#include <format>
#include <set>

namespace norvald::agenda {

  namespace {
    // quem não é do Google não tem id de agenda: agrupa pelo nome
    std::string idDaAgenda(const CalendarEvent& e) {
      return e.calendarId.empty() ? "n:" + e.calendarName : e.calendarId;
    }
  } // namespace

  FonteGoogle::FonteGoogle(CalendarService* calendario, HttpClient& http, GoaToken* token, Fuso fuso)
      : m_calendario(calendario) {
    if (token != nullptr) {
      m_escrita = std::make_unique<GoogleAgendaEscrita>(http, *token, fuso);
    }
    if (m_calendario != nullptr) {
      m_inscricao = m_calendario->addChangeCallback([this] {
        conferir();
        avisar();
      });
    }
  }

  FonteGoogle::~FonteGoogle() {
    *m_vivo = false;
    if (m_calendario != nullptr) {
      m_calendario->removeChangeCallback(m_inscricao);
    }
  }

  Fonte::Estado FonteGoogle::estado() const {
    if (m_calendario == nullptr || !m_calendario->enabled() || m_calendario->activeConfig().accounts.empty()) {
      return Estado::SemConta;
    }
    bool rede = false;
    bool conta = false;
    for (const auto& a : m_calendario->activeConfig().accounts) {
      const auto status = m_calendario->accountStatus(a);
      if (!status.failure) {
        continue;
      }
      using F = calendar::SyncFailure;
      rede = rede || *status.failure == F::Network || *status.failure == F::Timeout;
      conta = conta || *status.failure == F::Authentication || *status.failure == F::Credentials;
    }
    if (rede) {
      return Estado::SemInternet;
    }
    if (conta) {
      return Estado::SemConta;
    }
    return m_calendario->hasData() ? Estado::Pronto : Estado::Carregando;
  }

  std::vector<Agenda> FonteGoogle::agendas() const {
    std::vector<Agenda> saida;
    std::set<std::string> vistas;
    if (m_calendario == nullptr) {
      return saida;
    }
    // só as que aparecem marcadas no Google (as outras nem são lidas)
    std::set<std::string> comEvento;
    for (const auto& e : m_calendario->snapshot().events) {
      comEvento.insert(idDaAgenda(e));
    }
    for (const auto& s : m_calendario->googleSources()) {
      if ((s.defaultSelected || comEvento.contains(s.id)) && vistas.insert(s.id).second) {
        saida.push_back({s.id, s.name, s.colorHex, s.writable && m_escrita != nullptr});
      }
    }
    for (const auto& e : m_calendario->snapshot().events) {
      const auto id = idDaAgenda(e);
      if (vistas.insert(id).second) {
        saida.push_back({id, e.calendarName, e.colorHex, e.writable && m_escrita != nullptr});
      }
    }
    return saida;
  }

  std::vector<Evento> FonteGoogle::lidos() const {
    std::vector<Evento> saida;
    if (m_calendario == nullptr) {
      return saida;
    }
    saida.reserve(m_calendario->snapshot().events.size());
    for (const auto& c : m_calendario->snapshot().events) {
      if (c.declined) {
        continue;
      }
      Evento e;
      // o id só é único dentro da agenda; sem id (vdir), o começo desempata
      e.id = c.id.empty() ? std::format("{}@{}", c.title, c.start.time_since_epoch().count()) : c.id;
      e.agendaId = idDaAgenda(c);
      e.agendaNome = c.calendarName;
      e.cor = c.colorHex;
      e.titulo = c.title;
      e.local = c.location;
      e.descricao = semHtml(c.description);
      e.reuniao = c.meetUrl.empty() ? c.url : c.meetUrl;
      e.serieId = c.recurringEventId;
      e.inicio = std::chrono::floor<std::chrono::seconds>(c.start);
      e.fim = std::chrono::floor<std::chrono::seconds>(c.end);
      e.diaInteiro = c.allDay;
      e.editavel = c.writable && !c.calendarId.empty() && !c.id.empty() && m_escrita != nullptr;
      for (const auto& g : c.guests) {
        e.convidados.push_back({g.name, g.response, g.email});
      }
      saida.push_back(std::move(e));
    }
    return saida;
  }

  std::vector<Evento> FonteGoogle::eventos() const {
    auto lista = lidos();
    for (const auto& s : m_sobrepostas) {
      std::erase_if(lista, [&](const Evento& e) {
        return (!s.id.empty() && e.id == s.id) || (!s.serie.empty() && e.serieId == s.serie);
      });
      if (s.evento) {
        lista.push_back(*s.evento);
      }
    }
    return lista;
  }

  Evento FonteGoogle::montar(const Rascunho& r, const Evento* base) const {
    Evento e = base != nullptr ? *base : Evento{};
    e.agendaId = r.agendaId;
    e.titulo = r.titulo;
    e.local = r.local;
    e.descricao = r.descricao;
    e.inicio = r.inicio;
    e.fim = r.fim;
    e.diaInteiro = r.diaInteiro;
    for (const auto& a : agendas()) {
      if (a.id == r.agendaId) {
        e.agendaNome = a.nome;
        e.cor = base != nullptr && base->agendaId == r.agendaId ? base->cor : a.cor;
      }
    }
    return e;
  }

  std::uint64_t FonteGoogle::sobrepor(Sobreposta s) {
    s.ticket = ++m_ticket;
    s.ate = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    std::erase_if(m_sobrepostas, [&](const Sobreposta& o) { return !s.id.empty() && o.id == s.id; });
    m_sobrepostas.push_back(std::move(s));
    avisar();
    return m_ticket;
  }

  void FonteGoogle::terminar(std::uint64_t ticket, const std::string& erro, const std::string& id) {
    const auto it = std::ranges::find(m_sobrepostas, ticket, &Sobreposta::ticket);
    if (!erro.empty()) {
      m_erro = erro;
      if (it != m_sobrepostas.end()) {
        m_sobrepostas.erase(it);
      }
    } else if (it != m_sobrepostas.end() && it->id.empty()) {
      it->id = id;
      if (it->evento) {
        it->evento->id = id;
      }
    }
    atualizar();
    avisar();
  }

  void FonteGoogle::conferir() {
    if (m_sobrepostas.empty()) {
      return;
    }
    const auto lista = lidos();
    const auto agora = std::chrono::steady_clock::now();
    std::erase_if(m_sobrepostas, [&](const Sobreposta& s) {
      if (agora > s.ate) {
        return true;
      }
      if (!s.serie.empty()) {
        return std::ranges::none_of(lista, [&](const Evento& e) { return e.serieId == s.serie; });
      }
      if (s.id.empty()) {
        return false;
      }
      const auto it = std::ranges::find(lista, s.id, &Evento::id);
      if (!s.evento) {
        return it == lista.end();
      }
      return it != lista.end() && it->inicio == s.evento->inicio && it->fim == s.evento->fim
          && it->titulo == s.evento->titulo && it->local == s.evento->local && it->agendaId == s.evento->agendaId;
    });
  }

  void FonteGoogle::criar(const Rascunho& r, Criado aoCriar) {
    if (m_escrita == nullptr) {
      return;
    }
    Sobreposta s;
    Evento e = montar(r, nullptr);
    e.id = std::format("novo-{}", m_ticket + 1); // ainda não dá para editar
    s.evento = e;
    const auto t = sobrepor(std::move(s));
    m_escrita->criar(r, [this, t, aoCriar = std::move(aoCriar),
                         vivo = std::weak_ptr<bool>(m_vivo)](const std::string& erro, const std::string& id) {
      if (const auto v = vivo.lock(); v && *v) {
        if (erro.empty() && !id.empty() && aoCriar) {
          aoCriar(id);
        }
        terminar(t, erro, id);
      }
    });
  }

  void FonteGoogle::alterar(const Evento& antes, const Rascunho& depois, Alcance alcance) {
    if (m_escrita == nullptr || !antes.editavel) {
      return;
    }
    Sobreposta s;
    s.id = antes.id;
    s.evento = montar(depois, &antes);
    const auto t = sobrepor(std::move(s));
    m_escrita->alterar(
        antes, depois, alcance,
        [this, t, vivo = std::weak_ptr<bool>(m_vivo)](const std::string& erro, const std::string& id) {
          if (const auto v = vivo.lock(); v && *v) {
            terminar(t, erro, id);
          }
        }
    );
  }

  void FonteGoogle::apagar(const Evento& e, Alcance alcance) {
    if (m_escrita == nullptr || !e.editavel) {
      return;
    }
    Sobreposta s;
    s.id = e.id;
    if (alcance == Alcance::Todos) {
      s.serie = e.serieId;
    }
    const auto t = sobrepor(std::move(s));
    m_escrita->apagar(
        e, alcance, [this, t, vivo = std::weak_ptr<bool>(m_vivo)](const std::string& erro, const std::string& id) {
          if (const auto v = vivo.lock(); v && *v) {
            terminar(t, erro, id);
          }
        }
    );
  }

  void FonteGoogle::atualizar() {
    if (m_calendario != nullptr) {
      m_calendario->requestRefresh();
    }
  }

} // namespace norvald::agenda
