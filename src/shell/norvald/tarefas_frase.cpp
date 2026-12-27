#include "shell/norvald/tarefas_frase.h"

#include "shell/norvald/tarefas_datas.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <optional>

namespace norvald::tarefas {
  namespace {

    std::vector<std::string> palavrasDe(std::string_view s) {
      std::vector<std::string> out;
      std::string atual;
      for (const char c : s) {
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
          if (!atual.empty()) out.push_back(std::move(atual));
          atual.clear();
        } else {
          atual += c;
        }
      }
      if (!atual.empty()) out.push_back(std::move(atual));
      return out;
    }

    bool digitos(std::string_view s) {
      return !s.empty() && std::ranges::all_of(s, [](unsigned char c) { return std::isdigit(c) != 0; });
    }

    int numero(std::string_view s) {
      int v = 0;
      for (const char c : s) v = (v * 10) + (c - '0');
      return v;
    }

    // "9h", "9h30", "14:00"
    std::optional<std::string> horaDe(std::string_view p) {
      const auto sep = p.find_first_of("h:");
      if (sep == std::string_view::npos) return std::nullopt;
      const auto h = p.substr(0, sep);
      const auto m = p.substr(sep + 1);
      if (!digitos(h) || h.size() > 2 || numero(h) > 23) return std::nullopt;
      if (m.empty()) {
        if (p[sep] == ':') return std::nullopt;
      } else if (!digitos(m) || m.size() != 2 || numero(m) > 59) {
        return std::nullopt;
      }
      return std::format("{:02}:{:02}", numero(h), m.empty() ? 0 : numero(m));
    }

    // "15/12" ou "15/12/2027"; sem ano e já passada, é a do ano que vem
    std::string dataNumerica(std::string_view p, std::string_view hoje) {
      const auto a = p.find('/');
      if (a == std::string_view::npos) return {};
      const auto b = p.find('/', a + 1);
      const auto d = p.substr(0, a);
      const auto m = p.substr(a + 1, b == std::string_view::npos ? std::string_view::npos : b - a - 1);
      if (!digitos(d) || !digitos(m) || d.size() > 2 || m.size() > 2) return {};
      if (b != std::string_view::npos) {
        const auto y = p.substr(b + 1);
        if (!digitos(y) || (y.size() != 4 && y.size() != 2)) return {};
        return isoDe(y.size() == 2 ? 2000 + numero(y) : numero(y), numero(m), numero(d));
      }
      std::string iso = isoDe(anoDe(hoje), numero(m), numero(d));
      if (iso.empty() || iso < hoje) iso = isoDe(anoDe(hoje) + 1, numero(m), numero(d));
      return iso;
    }

    // "ter" e "dom" soltos são palavras comuns em português: só o nome inteiro vale
    int diaDaSemanaDito(std::string p) {
      if (p.ends_with("-feira")) p.resize(p.size() - 6);
      static constexpr std::string_view nomes[7] = {"domingo", "segunda", "terca", "quarta",
                                                    "quinta",  "sexta",   "sabado"};
      static constexpr std::string_view curtos[7] = {"", "seg", "", "qua", "qui", "sex", "sab"};
      for (int i = 0; i < 7; ++i) {
        if (p == nomes[i] || (!curtos[i].empty() && p == curtos[i])) return i;
      }
      return -1;
    }

  } // namespace

  std::string semAcento(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
      const auto c = static_cast<unsigned char>(s[i]);
      if (c == 0xC3 && i + 1 < s.size()) {
        // Latin-1 em UTF-8: maiúsculas 0x80–0x9E, minúsculas 0xA0–0xBE
        auto d = static_cast<unsigned char>(s[i + 1]) | 0x20U;
        char base = 0;
        if (d >= 0xA0 && d <= 0xA5) base = 'a';
        else if (d == 0xA7) base = 'c';
        else if (d >= 0xA8 && d <= 0xAB) base = 'e';
        else if (d >= 0xAC && d <= 0xAF) base = 'i';
        else if (d >= 0xB2 && d <= 0xB6) base = 'o';
        else if (d >= 0xB9 && d <= 0xBC) base = 'u';
        if (base != 0) {
          out += base;
          ++i;
          continue;
        }
      }
      out += c < 0x80 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c);
    }
    return out;
  }

  Frase lerFrase(std::string_view texto, std::string_view hoje, const std::vector<ListaDeTarefas>& listas) {
    Frase f;
    const auto palavras = palavrasDe(texto);
    std::vector<std::string> normais;
    normais.reserve(palavras.size());
    for (const auto& p : palavras) normais.push_back(semAcento(p));
    std::vector<bool> usada(palavras.size(), false);
    const auto usar = [&](std::size_t de, std::size_t n) {
      for (std::size_t i = de; i < de + n; ++i) usada[i] = true;
    };
    const auto marcarData = [&](std::string iso, std::size_t de, std::size_t n) {
      f.data = std::move(iso);
      f.dataDita.clear();
      for (std::size_t i = de; i < de + n; ++i) {
        f.dataDita += (i > de ? " " : "") + palavras[i];
      }
      usar(de, n);
    };

    for (std::size_t i = 0; i < palavras.size(); ++i) {
      if (usada[i]) continue;
      const std::string& p = normais[i];
      const std::string prox = i + 1 < normais.size() ? normais[i + 1] : std::string{};

      if (f.data.empty()) {
        if (p == "depois" && prox == "de" && i + 2 < normais.size() && normais[i + 2] == "amanha") {
          marcarData(somarDias(hoje, 2), i, 3);
          continue;
        }
        if (p == "hoje" || p == "amanha") {
          marcarData(somarDias(hoje, p == "hoje" ? 0 : 1), i, 1);
          continue;
        }
        // "segunda via" é documento, não dia
        if (const int d = diaDaSemanaDito(p); d >= 0 && !(p == "segunda" && prox == "via")) {
          marcarData(somarDias(hoje, (d - diaDaSemana(hoje) + 7) % 7), i, 1);
          continue;
        }
        if (const std::string iso = dataNumerica(p, hoje); !iso.empty()) {
          marcarData(iso, i, 1);
          continue;
        }
      }
      if (f.hora.empty()) {
        if ((p == "as") && horaDe(prox)) {
          usar(i, 1);
          continue;
        }
        if (const auto h = horaDe(p)) {
          f.hora = *h;
          usar(i, 1);
          continue;
        }
      }
      if (f.prioridade == 0 && p.size() == 2 && p[0] == 'p' && p[1] >= '1' && p[1] <= '4') {
        f.prioridade = p[1] - '0';
        usar(i, 1);
        continue;
      }
      if (p.size() > 1 && p[0] == '@') {
        f.etiquetas.push_back(palavras[i].substr(1));
        usar(i, 1);
        continue;
      }
      if (f.listaId.empty() && p.size() > 1 && p[0] == '#') {
        // o nome pode ter espaços ("#Minhas tarefas"): vale o mais longo que bate
        std::size_t melhor = 0;
        for (const auto& l : listas) {
          const auto nome = palavrasDe(semAcento(l.nome));
          if (nome.empty() || nome.size() <= melhor || i + nome.size() > normais.size()) continue;
          bool bate = p.substr(1) == nome[0];
          for (std::size_t k = 1; bate && k < nome.size(); ++k) bate = normais[i + k] == nome[k];
          if (bate) {
            melhor = nome.size();
            f.listaId = l.id;
            f.listaNome = l.nome;
          }
        }
        if (melhor > 0) usar(i, melhor);
      }
    }
    if (!f.hora.empty() && f.data.empty()) {
      f.data = std::string(hoje);
      f.dataDita = "Hoje";
    }
    for (std::size_t i = 0; i < palavras.size(); ++i) {
      if (usada[i]) continue;
      f.titulo += (f.titulo.empty() ? "" : " ") + palavras[i];
    }
    return f;
  }

} // namespace norvald::tarefas
