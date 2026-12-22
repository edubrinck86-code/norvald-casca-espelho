#include "shell/norvald/agenda_tempo.h"

#include <array>
#include <charconv>
#include <format>

namespace norvald::agenda {

  using namespace std::chrono;

  Fuso fusoLocal() {
    try {
      return current_zone();
    } catch (const std::runtime_error&) {
      return locate_zone("UTC");
    }
  }

  HoraLocal paraLocal(Fuso fuso, Instante t) {
    const auto l = fuso->to_local(t);
    const Dia d = floor<days>(l);
    return {d, static_cast<int>(duration_cast<minutes>(l - d).count())};
  }

  Instante paraInstante(Fuso fuso, Dia d, int minuto) {
    return floor<seconds>(fuso->to_sys(d + minutes(minuto), choose::earliest));
  }

  Dia dia(int ano, unsigned mes, unsigned d) { return local_days{year{ano} / month{mes} / day{d}}; }
  year_month_day civil(Dia d) { return year_month_day{d}; }
  unsigned diaDaSemana(Dia d) { return weekday{d}.c_encoding(); }
  Dia inicioDaSemana(Dia d) { return d - days(diaDaSemana(d)); }

  Dia inicioDaGradeDoMes(Dia d) {
    const auto c = civil(d);
    return inicioDaSemana(local_days{c.year() / c.month() / day{1}});
  }

  Dia somarMeses(Dia d, int meses) {
    const auto c = civil(d) + months(meses);
    return c.ok() ? local_days{c} : local_days{c.year() / c.month() / last};
  }

  FaixaDeDias diasDoEvento(const Evento& e, Fuso fuso) {
    const Dia primeiro = paraLocal(fuso, e.inicio).dia;
    Dia ultimo = primeiro;
    if (e.fim > e.inicio) {
      // o fim é exclusivo: quem acaba à meia-noite não ocupa o dia seguinte
      ultimo = paraLocal(fuso, e.fim - seconds(1)).dia;
    }
    return {primeiro, ultimo < primeiro ? primeiro : ultimo};
  }

  std::string isoData(Dia d) {
    const auto c = civil(d);
    return std::format(
        "{:04}-{:02}-{:02}", static_cast<int>(c.year()), static_cast<unsigned>(c.month()),
        static_cast<unsigned>(c.day())
    );
  }

  namespace {
    std::optional<int> numero(std::string_view s) {
      int v = 0;
      const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
      if (s.empty() || r.ec != std::errc{} || r.ptr != s.data() + s.size() || v < 0) {
        return std::nullopt;
      }
      return v;
    }

    std::optional<Dia> valida(int a, int m, int d) {
      const year_month_day c{year{a}, month{static_cast<unsigned>(m)}, day{static_cast<unsigned>(d)}};
      if (a < 1970 || a > 2200 || !c.ok()) {
        return std::nullopt;
      }
      return local_days{c};
    }
  } // namespace

  std::optional<Dia> deIsoData(std::string_view s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') {
      return std::nullopt;
    }
    const auto a = numero(s.substr(0, 4));
    const auto m = numero(s.substr(5, 2));
    const auto d = numero(s.substr(8, 2));
    return a && m && d ? valida(*a, *m, *d) : std::nullopt;
  }

  std::optional<Dia> lerData(std::string_view s, Dia hoje) {
    if (auto iso = deIsoData(s)) {
      return iso;
    }
    const auto b1 = s.find('/');
    if (b1 == std::string_view::npos) {
      return std::nullopt;
    }
    const auto b2 = s.find('/', b1 + 1);
    const auto d = numero(s.substr(0, b1));
    const auto m = numero(s.substr(b1 + 1, b2 == std::string_view::npos ? std::string_view::npos : b2 - b1 - 1));
    if (!d || !m) {
      return std::nullopt;
    }
    if (b2 != std::string_view::npos) {
      auto a = numero(s.substr(b2 + 1));
      if (!a) {
        return std::nullopt;
      }
      return valida(*a < 100 ? *a + 2000 : *a, *m, *d);
    }
    // sem ano: a próxima vez que essa data acontece
    const int ano = static_cast<int>(civil(hoje).year());
    auto neste = valida(ano, *m, *d);
    if (neste && *neste >= hoje) {
      return neste;
    }
    return valida(ano + 1, *m, *d);
  }

  std::string rfc3339(Fuso fuso, Instante t) {
    const auto info = fuso->get_info(t);
    const auto h = paraLocal(fuso, t);
    const int desvio = static_cast<int>(duration_cast<minutes>(info.offset).count());
    const int abs = desvio < 0 ? -desvio : desvio;
    return std::format(
        "{}T{:02}:{:02}:00{}{:02}:{:02}", isoData(h.dia), h.minuto / 60, h.minuto % 60, desvio < 0 ? '-' : '+',
        abs / 60, abs % 60
    );
  }

  std::string rotuloFuso(Fuso fuso, Instante t) {
    const int desvio = static_cast<int>(duration_cast<minutes>(fuso->get_info(t).offset).count());
    const int abs = desvio < 0 ? -desvio : desvio;
    auto s = std::format("GMT{}{:02}", desvio < 0 ? '-' : '+', abs / 60);
    if (abs % 60 != 0) {
      s += std::format(":{:02}", abs % 60);
    }
    return s;
  }

  std::string_view nomeDoMes(unsigned mes) {
    static constexpr std::array<std::string_view, 12> k{"janeiro", "fevereiro", "março",    "abril",
                                                        "maio",    "junho",     "julho",    "agosto",
                                                        "setembro", "outubro",  "novembro", "dezembro"};
    return mes >= 1 && mes <= 12 ? k[mes - 1] : std::string_view{};
  }

  std::string_view diaCurto(unsigned dds) {
    static constexpr std::array<std::string_view, 7> k{"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
    return k[dds % 7];
  }

  std::string_view diaLongo(unsigned dds) {
    static constexpr std::array<std::string_view, 7> k{"domingo",      "segunda-feira", "terça-feira", "quarta-feira",
                                                       "quinta-feira", "sexta-feira",   "sábado"};
    return k[dds % 7];
  }

  std::string horaCurta(int m) {
    return m % 60 == 0 ? std::format("{}h", m / 60) : std::format("{}:{:02}", m / 60, m % 60);
  }

  std::string horaCheia(int m) { return std::format("{:02}:{:02}", m / 60, m % 60); }

  std::optional<int> lerHora(std::string_view s) {
    if (s.ends_with("hs")) {
      s.remove_suffix(2);
    }
    auto sep = s.find_first_of("h:");
    const auto h = numero(s.substr(0, sep));
    int min = 0;
    if (sep != std::string_view::npos && sep + 1 < s.size()) {
      const auto resto = s.substr(sep + 1);
      const auto m = numero(resto);
      if (!m || resto.size() != 2) {
        return std::nullopt;
      }
      min = *m;
    } else if (sep != std::string_view::npos && s[sep] == ':') {
      return std::nullopt;
    }
    if (!h || *h > 24 || min > 59 || (*h == 24 && min != 0)) {
      return std::nullopt;
    }
    return *h * 60 + min;
  }

  std::string tituloDaSemana(Dia primeiro, Dia ultimo) {
    const auto a = civil(primeiro);
    const auto b = civil(ultimo);
    const auto mesA = nomeDoMes(static_cast<unsigned>(a.month()));
    const auto mesB = nomeDoMes(static_cast<unsigned>(b.month()));
    if (a.month() == b.month() && a.year() == b.year()) {
      return std::format("{} de {}", mesA, static_cast<int>(a.year()));
    }
    // "março" tem 5 letras e 6 bytes: as três primeiras não cortam o ç
    const auto curto = [](std::string_view m) { return std::string(m.substr(0, 3)) + "."; };
    if (a.year() == b.year()) {
      return std::format("{} – {} de {}", curto(mesA), curto(mesB), static_cast<int>(b.year()));
    }
    return std::format(
        "{} de {} – {} de {}", curto(mesA), static_cast<int>(a.year()), curto(mesB), static_cast<int>(b.year())
    );
  }

  std::string dataPorExtenso(Dia d) {
    const auto c = civil(d);
    return std::format(
        "{}, {} de {}", diaLongo(diaDaSemana(d)), static_cast<unsigned>(c.day()),
        nomeDoMes(static_cast<unsigned>(c.month()))
    );
  }

  std::string quandoDoEvento(const Evento& e, Fuso fuso) {
    const auto faixa = diasDoEvento(e, fuso);
    if (e.diaInteiro) {
      return faixa.primeiro == faixa.ultimo
          ? dataPorExtenso(faixa.primeiro)
          : std::format("{} – {}", dataPorExtenso(faixa.primeiro), dataPorExtenso(faixa.ultimo));
    }
    const auto i = paraLocal(fuso, e.inicio);
    const auto f = paraLocal(fuso, e.fim);
    if (i.dia == faixa.ultimo) {
      return std::format("{} · {} – {}", dataPorExtenso(i.dia), horaCheia(i.minuto), horaCheia(f.minuto));
    }
    return std::format(
        "{} {} – {} {}", dataPorExtenso(i.dia), horaCheia(i.minuto), dataPorExtenso(f.dia), horaCheia(f.minuto)
    );
  }

} // namespace norvald::agenda
