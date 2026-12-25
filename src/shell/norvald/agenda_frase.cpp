#include "shell/norvald/agenda_frase.h"

#include "shell/norvald/agenda_tempo.h"

#include <array>
#include <charconv>
#include <utility>
#include <vector>

namespace norvald::agenda {

  using std::chrono::days;

  namespace {

    // minúsculo e sem acento (só o que o português usa)
    std::string simples(std::string_view s) {
      static constexpr std::array<std::pair<std::string_view, char>, 24> k{{
          {"á", 'a'}, {"à", 'a'}, {"â", 'a'}, {"ã", 'a'}, {"é", 'e'}, {"ê", 'e'}, {"í", 'i'}, {"ó", 'o'},
          {"ô", 'o'}, {"õ", 'o'}, {"ú", 'u'}, {"ç", 'c'}, {"Á", 'a'}, {"À", 'a'}, {"Â", 'a'}, {"Ã", 'a'},
          {"É", 'e'}, {"Ê", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ô", 'o'}, {"Õ", 'o'}, {"Ú", 'u'}, {"Ç", 'c'},
      }};
      std::string out;
      for (std::size_t i = 0; i < s.size();) {
        bool achou = false;
        for (const auto& [de, para] : k) {
          if (s.substr(i).starts_with(de)) {
            out += para;
            i += de.size();
            achou = true;
            break;
          }
        }
        if (!achou) {
          const char c = s[i++];
          out += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        }
      }
      while (!out.empty() && (out.back() == ',' || out.back() == '.' || out.back() == ';')) {
        out.pop_back();
      }
      return out;
    }

    struct Palavra {
      std::string original;
      std::string simples;
      bool usada = false;
    };

    std::optional<int> inteiro(std::string_view s) {
      int v = 0;
      const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
      if (s.empty() || r.ec != std::errc{} || r.ptr != s.data() + s.size()) {
        return std::nullopt;
      }
      return v;
    }

    // hora que se reconhece sozinha: tem "h" ou ":" (número solto só vale depois de "às"/"das")
    std::optional<int> horaExplicita(std::string_view s) {
      if (s.find_first_of("h:") == std::string_view::npos) {
        return std::nullopt;
      }
      return lerHora(s);
    }

    std::vector<Palavra> separar(std::string_view texto) {
      std::vector<Palavra> out;
      const auto juntar = [&](std::string_view p) {
        if (!p.empty()) {
          out.push_back({std::string(p), simples(p), false});
        }
      };
      std::size_t ini = 0;
      while (ini <= texto.size()) {
        const auto fim = texto.find(' ', ini);
        const auto p = texto.substr(ini, fim == std::string_view::npos ? std::string_view::npos : fim - ini);
        // "15h-16h" e "14:00–15:00" viram três palavras
        std::size_t traco = p.find('-');
        std::size_t largura = 1;
        if (traco == std::string_view::npos) {
          traco = p.find("–");
          largura = std::string_view("–").size();
        }
        if (!p.starts_with("norvald://") && traco != std::string_view::npos && traco > 0 && lerHora(simples(p.substr(0, traco)))
            && horaExplicita(simples(p.substr(traco + largura)))) {
          juntar(p.substr(0, traco));
          juntar("-");
          juntar(p.substr(traco + largura));
        } else {
          juntar(p);
        }
        if (fim == std::string_view::npos) {
          break;
        }
        ini = fim + 1;
      }
      return out;
    }

    int diaDaSemanaDe(std::string_view s) {
      static constexpr std::array<std::string_view, 7> k{"domingo", "segunda", "terca",  "quarta",
                                                         "quinta",  "sexta",   "sabado"};
      for (std::size_t i = 0; i < k.size(); ++i) {
        if (s == k[i] || (i >= 1 && i <= 5 && s == std::string(k[i]) + "-feira")) {
          return static_cast<int>(i);
        }
      }
      return -1;
    }

    unsigned mesDe(std::string_view s) {
      for (unsigned m = 1; m <= 12; ++m) {
        if (s == simples(nomeDoMes(m))) {
          return m;
        }
      }
      return 0;
    }

    bool liga(std::string_view s) {
      return s == "no" || s == "na" || s == "em" || s == "as" || s == "das" || s == "de" || s == "dia" || s == "o";
    }

    // consome as preposições coladas antes do trecho usado
    void engolirAntes(std::vector<Palavra>& p, std::size_t i) {
      while (i > 0 && !p[i - 1].usada && liga(p[i - 1].simples)) {
        p[--i].usada = true;
      }
    }

    void acharDia(std::vector<Palavra>& p, Dia hoje, Frase& f) {
      const auto n = p.size();
      const auto em = [&](std::size_t i) -> std::string_view { return i < n ? std::string_view(p[i].simples) : ""; };
      for (std::size_t i = 0; i < n && !f.dia; ++i) {
        std::size_t quantas = 0;
        std::size_t ini = i;
        const auto s = em(i);
        if (s == "depois" && em(i + 1) == "de" && em(i + 2) == "amanha") {
          f.dia = hoje + days(2);
          quantas = 3;
        } else if (s == "hoje") {
          f.dia = hoje;
          quantas = 1;
        } else if (s == "amanha") {
          f.dia = hoje + days(1);
          quantas = 1;
        } else if (const int dds = diaDaSemanaDe(s); dds >= 0) {
          int falta = (dds - static_cast<int>(diaDaSemana(hoje)) + 7) % 7;
          quantas = 1;
          bool proxima = false;
          if (em(i + 1) == "que" && em(i + 2) == "vem") {
            proxima = true;
            quantas = 3;
          }
          if (i > 0 && (em(i - 1) == "proxima" || em(i - 1) == "proximo")) {
            proxima = true;
            --ini;
            ++quantas;
          }
          f.dia = hoje + days(proxima && falta == 0 ? 7 : falta);
        } else if (s.find('/') != std::string_view::npos) {
          if (auto d = lerData(s, hoje)) {
            f.dia = *d;
            quantas = 1;
          }
        } else if (const auto num = inteiro(s); num && *num >= 1 && *num <= 31) {
          if (em(i + 1) == "de" && mesDe(em(i + 2)) != 0) {
            const unsigned mes = mesDe(em(i + 2));
            quantas = 3;
            int ano = static_cast<int>(civil(hoje).year());
            if (em(i + 3) == "de") {
              if (const auto a = inteiro(em(i + 4)); a && *a >= 2000) {
                ano = *a;
                quantas = 5;
              }
            }
            std::chrono::year_month_day c{std::chrono::year{ano}, std::chrono::month{mes},
                                          std::chrono::day{static_cast<unsigned>(*num)}};
            if (c.ok() && Dia{c} < hoje && quantas == 3) {
              c = std::chrono::year{ano + 1} / c.month() / c.day();
            }
            if (c.ok()) {
              f.dia = Dia{c};
            }
          } else if (i > 0 && em(i - 1) == "dia") {
            // "dia 25": o próximo dia 25 (pula o mês que não tem)
            const auto c = civil(hoje);
            for (int k = 0; k < 12 && !f.dia; ++k) {
              const auto ym = c.year() / c.month() + std::chrono::months(k);
              const std::chrono::year_month_day t = ym / std::chrono::day{static_cast<unsigned>(*num)};
              if (t.ok() && Dia{t} >= hoje) {
                f.dia = Dia{t};
              }
            }
            quantas = 1;
          }
        }
        if (f.dia) {
          for (std::size_t k = ini; k < ini + quantas && k < n; ++k) {
            p[k].usada = true;
          }
          engolirAntes(p, ini);
        }
      }
    }

    void acharDuracao(std::vector<Palavra>& p, std::optional<int>& duracao) {
      for (std::size_t i = 0; i + 1 < p.size(); ++i) {
        if (p[i].usada || p[i].simples != "por" || p[i + 1].usada) {
          continue;
        }
        std::string_view q = p[i + 1].simples;
        std::size_t usadas = 2;
        std::string_view unidade = i + 2 < p.size() ? std::string_view(p[i + 2].simples) : "";
        int fator = 0;
        std::optional<int> v = inteiro(q);
        if (q == "uma") {
          v = 1;
        }
        if (v && (unidade == "min" || unidade == "minutos")) {
          fator = 1;
          usadas = 3;
        } else if (v && (unidade == "h" || unidade == "hora" || unidade == "horas")) {
          fator = 60;
          usadas = 3;
        } else if (q.ends_with("min")) {
          v = inteiro(q.substr(0, q.size() - 3));
          fator = 1;
        } else if (auto h = horaExplicita(q)) {
          v = *h;
          fator = 1;
        }
        if (v && fator != 0 && *v > 0) {
          duracao = *v * fator;
          for (std::size_t k = i; k < i + usadas; ++k) {
            p[k].usada = true;
          }
          return;
        }
      }
    }

    void acharHoras(std::vector<Palavra>& p, Frase& f) {
      const auto n = p.size();
      const auto lerEm = [&](std::size_t i, bool anunciada) -> std::optional<int> {
        if (i >= n || p[i].usada) {
          return std::nullopt;
        }
        const std::string_view s = p[i].simples;
        if (s == "meio-dia") {
          return 12 * 60;
        }
        if (s == "meia-noite") {
          return 0;
        }
        return anunciada ? lerHora(s) : horaExplicita(s);
      };
      for (std::size_t i = 0; i < n; ++i) {
        const bool anunciada = i > 0 && !p[i - 1].usada && (p[i - 1].simples == "as" || p[i - 1].simples == "das");
        const auto h = lerEm(i, anunciada);
        if (!h) {
          continue;
        }
        f.inicio = *h;
        p[i].usada = true;
        engolirAntes(p, i);
        std::size_t j = i + 1;
        if (j + 1 < n) {
          const std::string_view c = p[j].simples;
          if (c == "as" || c == "a" || c == "ate" || c == "-") {
            std::size_t k = j + 1;
            if (c == "ate" && k + 1 < n && p[k].simples == "as") {
              ++k;
            }
            if (const auto h2 = lerEm(k, true)) {
              f.fim = *h2 <= *h ? *h2 + 24 * 60 : *h2;
              for (std::size_t u = j; u <= k; ++u) {
                p[u].usada = true;
              }
            }
          }
        }
        return;
      }
    }

  } // namespace

  Frase lerFrase(std::string_view texto, Dia hoje) {
    Frase f;
    auto p = separar(texto);
    for (auto& q : p) {
      if (q.original.starts_with("norvald://")) {
        f.origem = q.original;
        q.usada = true;
      }
    }
    acharDia(p, hoje, f);
    std::optional<int> duracao;
    acharDuracao(p, duracao);
    acharHoras(p, f);
    if (f.inicio && !f.fim) {
      f.fim = *f.inicio + duracao.value_or(60);
      f.fimSuposto = !duracao;
    }
    for (const auto& q : p) {
      if (!q.usada) {
        f.titulo += (f.titulo.empty() ? "" : " ") + q.original;
      }
    }
    while (!f.titulo.empty() && (f.titulo.back() == ',' || f.titulo.back() == ' ')) {
      f.titulo.pop_back();
    }
    return f;
  }

} // namespace norvald::agenda
