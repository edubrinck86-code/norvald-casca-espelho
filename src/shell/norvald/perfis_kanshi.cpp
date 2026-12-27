#include "shell/norvald/perfis_kanshi.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace norvald::telas {

  namespace {

    // "1" e "1.25", sem zeros sobrando
    std::string numero(double v, int casas) {
      // to_chars não depende do locale: em pt_BR o snprintf escreveria vírgula e o kanshi não leria
      char b[32];
      const auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::fixed, casas);
      std::string s(b, r.ptr);
      if (s.find('.') != std::string::npos) {
        while (s.back() == '0') {
          s.pop_back();
        }
        if (s.back() == '.') {
          s.pop_back();
        }
      }
      return s;
    }

    std::string nomeKanshi(const std::string& n) {
      const bool simples = std::ranges::all_of(n, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.'; });
      return simples ? n : "\"" + n + "\"";
    }

    std::string aparar(std::string_view s) {
      while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\n')) {
        s.remove_prefix(1);
      }
      while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n' || s.back() == '\r')) {
        s.remove_suffix(1);
      }
      return std::string(s);
    }

  } // namespace

  std::string linhaSaida(const SaidaKanshi& s) {
    std::string l = "output " + nomeKanshi(s.nome) + (s.ativa ? " enable" : " disable");
    if (!s.ativa) {
      return l;
    }
    if (s.largura > 0 && s.altura > 0) {
      l += " mode " + std::to_string(s.largura) + "x" + std::to_string(s.altura);
      if (s.hz > 0.0) {
        l += "@" + numero(s.hz, 3) + "Hz";
      }
    }
    l += " position " + std::to_string(s.x) + "," + std::to_string(s.y);
    l += " scale " + numero(s.escala, 2);
    return l;
  }

  std::string textoPerfil(const PerfilKanshi& p) {
    std::string t = "profile " + p.nome + " {\n";
    for (const auto& s : p.saidas) {
      t += "  " + linhaSaida(s) + "\n";
    }
    for (const auto& e : p.exec) {
      t += "  exec " + e + "\n";
    }
    t += "}\n";
    return t;
  }

  std::vector<Retangulo> disposicao(
      int larguraInterno, int alturaInterno, const std::vector<std::pair<int, int>>& externos, Lado lado
  ) {
    std::vector<std::pair<int, int>> fila; // tamanhos na ordem da tela
    const bool antes = lado == Lado::Esquerda || lado == Lado::Acima;
    if (antes) {
      fila.insert(fila.end(), externos.begin(), externos.end());
      fila.emplace_back(larguraInterno, alturaInterno);
    } else {
      fila.emplace_back(larguraInterno, alturaInterno);
      fila.insert(fila.end(), externos.begin(), externos.end());
    }
    const bool horizontal = lado == Lado::Direita || lado == Lado::Esquerda;
    std::vector<Retangulo> pos;
    int cursor = 0;
    for (const auto& [w, h] : fila) {
      pos.push_back(horizontal ? Retangulo{cursor, 0, w, h} : Retangulo{0, cursor, w, h});
      cursor += horizontal ? w : h;
    }
    std::vector<Retangulo> out;
    const std::size_t iInterno = antes ? externos.size() : 0;
    out.push_back(pos[iInterno]);
    for (std::size_t i = 0; i < externos.size(); ++i) {
      out.push_back(pos[antes ? i : i + 1]);
    }
    return out;
  }

  Lado ladoAtual(const Retangulo& interno, const Retangulo& externo) {
    const int dx = externo.x - interno.x;
    const int dy = externo.y - interno.y;
    if (std::abs(dx) >= std::abs(dy)) {
      return dx < 0 ? Lado::Esquerda : Lado::Direita;
    }
    return dy < 0 ? Lado::Acima : Lado::Abaixo;
  }

  const char* rotuloLado(Lado l) {
    switch (l) {
    case Lado::Direita: return "À direita";
    case Lado::Esquerda: return "À esquerda";
    case Lado::Acima: return "Acima";
    case Lado::Abaixo: return "Abaixo";
    }
    return "À direita";
  }

  std::vector<std::string> argsWlrRandr(const std::vector<SaidaKanshi>& saidas) {
    std::vector<std::string> a{"wlr-randr"};
    for (const auto& s : saidas) {
      a.insert(a.end(), {"--output", s.nome});
      if (!s.ativa) {
        a.emplace_back("--off");
        continue;
      }
      a.emplace_back("--on");
      if (s.largura > 0 && s.altura > 0) {
        std::string m = std::to_string(s.largura) + "x" + std::to_string(s.altura);
        if (s.hz > 0.0) {
          m += "@" + numero(s.hz, 3) + "Hz";
        }
        a.insert(a.end(), {"--mode", m});
      }
      a.insert(a.end(), {"--pos", std::to_string(s.x) + "," + std::to_string(s.y), "--scale", numero(s.escala, 2)});
    }
    return a;
  }

  std::set<std::string> saidasDoBloco(std::string_view bloco) {
    std::set<std::string> out;
    std::size_t i = 0;
    while (i < bloco.size()) {
      auto fim = bloco.find('\n', i);
      if (fim == std::string_view::npos) {
        fim = bloco.size();
      }
      const std::string l = aparar(bloco.substr(i, fim - i));
      i = fim + 1;
      if (l.rfind("output ", 0) != 0) {
        continue;
      }
      std::string resto = aparar(std::string_view(l).substr(7));
      if (resto.empty()) {
        continue;
      }
      if (resto[0] == '"') {
        const auto f = resto.find('"', 1);
        out.insert(resto.substr(1, f == std::string::npos ? std::string::npos : f - 1));
      } else {
        out.insert(resto.substr(0, resto.find_first_of(" \t")));
      }
    }
    return out;
  }

  std::string substituirPerfil(std::string_view arquivo, const PerfilKanshi& novo) {
    std::set<std::string> conjunto;
    for (const auto& s : novo.saidas) {
      conjunto.insert(s.nome);
    }
    std::string out;
    std::size_t i = 0;
    while (i < arquivo.size()) {
      // acha o próximo "profile" no começo de linha
      std::size_t p = i;
      std::size_t achado = std::string_view::npos;
      while (p < arquivo.size()) {
        auto fim = arquivo.find('\n', p);
        if (fim == std::string_view::npos) {
          fim = arquivo.size();
        }
        if (aparar(arquivo.substr(p, fim - p)).rfind("profile", 0) == 0 &&
            arquivo.substr(p, fim - p).find('{') != std::string_view::npos) {
          achado = p;
          break;
        }
        p = fim + 1;
      }
      if (achado == std::string_view::npos) {
        out.append(arquivo.substr(i));
        break;
      }
      // fecha o bloco pela chave
      int nivel = 0;
      std::size_t q = achado;
      bool abriu = false;
      for (; q < arquivo.size(); ++q) {
        if (arquivo[q] == '{') {
          ++nivel;
          abriu = true;
        } else if (arquivo[q] == '}' && --nivel == 0 && abriu) {
          ++q;
          break;
        }
      }
      if (q < arquivo.size() && arquivo[q] == '\n') {
        ++q;
      }
      const auto bloco = arquivo.substr(achado, q - achado);
      out.append(arquivo.substr(i, achado - i));
      if (saidasDoBloco(bloco) != conjunto) {
        out.append(bloco);
      }
      i = q;
    }
    if (!out.empty() && out.back() != '\n') {
      out += '\n';
    }
    out += textoPerfil(novo);
    return out;
  }

} // namespace norvald::telas
