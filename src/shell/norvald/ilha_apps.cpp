#include "shell/norvald/ilha_apps.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>
#include <format>
#include <nlohmann/json.hpp>

namespace norvald::ilha {

  namespace {
    using nlohmann::json;
    using std::chrono::sys_days;
    using std::chrono::year_month_day;

    std::string texto(const json& o, const char* chave) {
      const auto it = o.find(chave);
      return it != o.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }
    bool sim(const json& o, const char* chave) {
      const auto it = o.find(chave);
      return it != o.end() && it->is_boolean() && it->get<bool>();
    }
    std::int64_t numero(const json& o, const char* chave) {
      const auto it = o.find(chave);
      return it != o.end() && it->is_number_integer() ? it->get<std::int64_t>() : 0;
    }

    std::optional<int> algarismos(std::string_view s) {
      int v = 0;
      const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
      return r.ec == std::errc{} && r.ptr == s.data() + s.size() ? std::optional<int>(v) : std::nullopt;
    }

    std::optional<year_month_day> dia(std::string_view iso) {
      if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-') {
        return std::nullopt;
      }
      const auto a = algarismos(iso.substr(0, 4));
      const auto m = algarismos(iso.substr(5, 2));
      const auto d = algarismos(iso.substr(8, 2));
      if (!a || !m || !d || *m < 1 || *d < 1) {
        return std::nullopt;
      }
      const year_month_day r{std::chrono::year{*a}, std::chrono::month{static_cast<unsigned>(*m)},
                             std::chrono::day{static_cast<unsigned>(*d)}};
      return r.ok() ? std::optional(r) : std::nullopt;
    }

    std::string iso(const year_month_day& d) {
      return std::format(
          "{:04}-{:02}-{:02}", static_cast<int>(d.year()), static_cast<unsigned>(d.month()),
          static_cast<unsigned>(d.day())
      );
    }

    // hora daqui (mktime), não UTC: o app diz "09:00" do fuso do computador
    std::optional<std::chrono::system_clock::time_point> instante(const year_month_day& d, std::string_view hora) {
      std::tm t{};
      t.tm_year = static_cast<int>(d.year()) - 1900;
      t.tm_mon = static_cast<int>(static_cast<unsigned>(d.month())) - 1;
      t.tm_mday = static_cast<int>(static_cast<unsigned>(d.day()));
      t.tm_isdst = -1;
      if (!hora.empty()) {
        if (hora.size() != 5 || hora[2] != ':') {
          return std::nullopt;
        }
        const auto h = algarismos(hora.substr(0, 2));
        const auto m = algarismos(hora.substr(3, 2));
        if (!h || !m) {
          return std::nullopt;
        }
        t.tm_hour = *h;
        t.tm_min = *m;
      }
      return std::chrono::system_clock::from_time_t(std::mktime(&t));
    }

    std::string diaLocal(std::chrono::system_clock::time_point quando) {
      const std::time_t tt = std::chrono::system_clock::to_time_t(quando);
      std::tm t{};
      localtime_r(&tt, &t);
      return std::format("{:04}-{:02}-{:02}", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    }
  } // namespace

  std::string hojeIso() { return diaLocal(std::chrono::system_clock::now()); }

  std::string pedidoDaAgenda(std::chrono::system_clock::time_point agora) {
    return json{
        {"botao", "agenda_ver"},
        {"de", diaLocal(agora - std::chrono::days{92})},
        {"ate", diaLocal(agora + std::chrono::days{360})}, // o app recusa o pedido inteiro além de 364 dias
    }.dump();
  }

  std::optional<std::vector<CalendarEvent>> lerAgenda(std::string_view resposta) {
    const auto j = json::parse(resposta, nullptr, false);
    if (!j.is_object() || !sim(j, "certo") || !j.contains("compromissos") || !j["compromissos"].is_array()) {
      return std::nullopt;
    }
    std::vector<CalendarEvent> eventos;
    for (const auto& c : j["compromissos"]) {
      if (!c.is_object()) {
        continue;
      }
      const auto primeiro = dia(texto(c, "dia"));
      if (!primeiro) {
        continue;
      }
      const auto ultimo = dia(texto(c, "ate_dia")).value_or(*primeiro);
      CalendarEvent ev;
      ev.id = texto(c, "id");
      ev.title = texto(c, "titulo");
      ev.calendarName = texto(c, "agenda");
      ev.location = texto(c, "local");
      ev.allDay = sim(c, "dia_inteiro");
      std::optional<std::chrono::system_clock::time_point> comeca;
      std::optional<std::chrono::system_clock::time_point> acaba;
      if (ev.allDay) { // o app diz o último dia; o calendário deles espera a meia-noite seguinte
        comeca = instante(*primeiro, {});
        acaba = instante(year_month_day{sys_days{ultimo} + std::chrono::days{1}}, {});
      } else {
        const auto inicio = texto(c, "inicio");
        const auto fim = texto(c, "fim");
        comeca = inicio.empty() ? std::nullopt : instante(*primeiro, inicio);
        acaba = fim.empty() ? comeca : instante(ultimo, fim);
      }
      if (!comeca) {
        continue;
      }
      ev.start = *comeca;
      ev.end = std::max(ev.start, acaba.value_or(ev.start));
      eventos.push_back(std::move(ev));
    }
    return eventos;
  }

  Tarefas lerTarefas(std::string_view resposta) {
    Tarefas t;
    const auto j = json::parse(resposta, nullptr, false);
    if (!j.is_object()) {
      t.erro = "O app Tarefas não respondeu.";
      return t;
    }
    if (!sim(j, "certo") || !j.contains("tarefas") || !j["tarefas"].is_array()) {
      t.erro = texto(j, "erro");
      if (t.erro.empty()) {
        t.erro = "O app Tarefas não respondeu.";
      }
      return t;
    }
    t.certo = true;
    for (const auto& x : j["tarefas"]) {
      if (x.is_object() && !texto(x, "id").empty()) {
        t.todas.push_back({texto(x, "id"), texto(x, "titulo"), texto(x, "dia"), texto(x, "lista"), sim(x, "feita")});
      }
    }
    return t;
  }

  std::string lerResposta(std::string_view resposta) {
    const auto j = json::parse(resposta, nullptr, false);
    if (j.is_object() && sim(j, "certo")) {
      return {};
    }
    const auto erro = j.is_object() ? texto(j, "erro") : std::string{};
    return erro.empty() ? "O app não respondeu; nada mudou." : erro;
  }

  std::string pedidoDeConcluir(const std::string& id, bool feita) {
    return json{{"botao", "tarefas_concluir"}, {"id", id}, {"feita", feita ? "sim" : "nao"}}.dump();
  }

  Quando quando(const Tarefa& t, std::string_view hoje) {
    if (t.feita && !t.agora) {
      return Quando::Feita;
    }
    const auto d = dia(t.dia);
    const auto h = dia(hoje);
    if (!d || !h) {
      return Quando::SemData;
    }
    if (sys_days{*d} < sys_days{*h}) {
      return Quando::Atrasada;
    }
    if (*d == *h) {
      return Quando::Hoje;
    }
    // a semana vai até domingo, como no calendário ao lado
    const std::chrono::weekday w{sys_days{*h}};
    const auto domingo = sys_days{*h} + (std::chrono::Sunday - w);
    return sys_days{*d} <= domingo ? Quando::Semana : Quando::Depois;
  }

  std::string_view nomeDe(Quando q) {
    static constexpr std::array<std::string_view, 6> kNomes{"Atrasadas", "Hoje",     "Esta semana",
                                                            "Depois",    "Sem data", "Feitas"};
    return kNomes[static_cast<std::size_t>(q)];
  }

  std::string diaDito(std::string_view quem, std::string_view hoje) {
    const auto d = dia(quem);
    const auto h = dia(hoje);
    if (!d || !h) {
      return {};
    }
    const auto falta = (sys_days{*d} - sys_days{*h}).count();
    if (falta == -1) {
      return "ontem";
    }
    if (falta == 0) {
      return "hoje";
    }
    if (falta == 1) {
      return "amanhã";
    }
    if (falta > 1 && falta < 7) {
      static constexpr std::array<const char*, 7> kDias{"domingo", "segunda", "terça", "quarta",
                                                        "quinta",  "sexta",   "sábado"};
      return kDias[std::chrono::weekday{sys_days{*d}}.c_encoding()];
    }
    const auto curto = std::format("{:02}/{:02}", static_cast<unsigned>(d->day()), static_cast<unsigned>(d->month()));
    return d->year() == h->year() ? curto : std::format("{}/{}", curto, static_cast<int>(d->year()));
  }

  std::string resumoDasTarefas(const std::vector<Tarefa>& todas, std::string_view hoje) {
    std::array<int, 6> n{};
    for (const auto& t : todas) {
      if (t.feita) {
        continue;
      }
      ++n[static_cast<std::size_t>(quando(t, hoje))];
    }
    const int atrasadas = n[0];
    const int semana = n[1] + n[2];
    const int abertas = atrasadas + semana + n[3] + n[4];
    if (abertas == 0) {
      return "Tudo feito";
    }
    std::string s = semana == 0 ? "Nada para esta semana" : std::format("{} para esta semana", semana);
    if (atrasadas > 0) {
      s += std::format(", {} {}", atrasadas, atrasadas == 1 ? "atrasada" : "atrasadas");
    }
    return s + std::format(", {} {} ao todo", abertas, abertas == 1 ? "aberta" : "abertas");
  }

  Correio lerCorreio(std::string_view resposta) {
    Correio c;
    const auto j = json::parse(resposta, nullptr, false);
    if (!j.is_object() || !j.contains("nao_lidas")) {
      return c;
    }
    c.certo = true;
    c.naoLidas = static_cast<int>(std::max<std::int64_t>(0, numero(j, "nao_lidas")));
    c.quando = numero(j, "quando");
    if (const auto it = j.find("ultimas"); it != j.end() && it->is_array()) {
      for (const auto& x : *it) {
        if (x.is_object()) {
          c.ultimas.push_back({texto(x, "chave"), texto(x, "de"), texto(x, "assunto"), numero(x, "data")});
        }
      }
    }
    return c;
  }

} // namespace norvald::ilha
