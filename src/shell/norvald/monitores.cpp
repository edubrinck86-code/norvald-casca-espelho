#include "shell/norvald/monitores.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace norvald::telas {

  namespace {

    std::string aparar(std::string_view s) {
      while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
      }
      while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
      }
      return std::string(s);
    }

    bool comecaCom(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }

    // "1920x1080 px, 59.939999 Hz (preferred, current)"
    bool lerModo(std::string_view linha, Modo& m) {
      const auto x = linha.find('x');
      const auto px = linha.find(" px,");
      const auto hz = linha.find(" Hz");
      if (x == std::string_view::npos || px == std::string_view::npos || hz == std::string_view::npos || x > px) {
        return false;
      }
      const std::string l(linha.substr(0, x));
      const std::string a(linha.substr(x + 1, px - x - 1));
      const std::string f(aparar(linha.substr(px + 4, hz - px - 4)));
      char* fim = nullptr;
      m.largura = static_cast<int>(std::strtol(l.c_str(), &fim, 10));
      if (fim == l.c_str()) {
        return false;
      }
      m.altura = static_cast<int>(std::strtol(a.c_str(), &fim, 10));
      m.hz = std::strtod(f.c_str(), &fim);
      const auto resto = linha.substr(hz);
      m.preferido = resto.find("preferred") != std::string_view::npos;
      m.atual = resto.find("current") != std::string_view::npos;
      return m.largura > 0 && m.altura > 0 && m.hz > 0.0;
    }

    bool mesmoModo(const Modo& a, const Modo& b) {
      return a.largura == b.largura && a.altura == b.altura && std::abs(a.hz - b.hz) < 0.005;
    }

  } // namespace

  bool Monitor::interno() const {
    return comecaCom(nome, "eDP") || comecaCom(nome, "LVDS") || comecaCom(nome, "DSI");
  }

  const Modo* Monitor::modoAtual() const {
    for (const auto& m : modos) {
      if (m.atual) {
        return &m;
      }
    }
    return nullptr;
  }

  const Modo* Monitor::modoPadrao() const {
    const Modo* maior = nullptr;
    for (const auto& m : modos) {
      if (m.preferido) {
        return &m;
      }
      if (maior == nullptr || static_cast<long>(m.largura) * m.altura > static_cast<long>(maior->largura) * maior->altura) {
        maior = &m;
      }
    }
    return maior;
  }

  double escalaPadrao(const Monitor& m) {
    const Modo* nativo = m.modoPadrao();
    if (!m.interno() || nativo == nullptr || m.larguraMm <= 0) {
      return 1.0;
    }
    constexpr double kMmPorPolegada = 25.4;
    constexpr double kPppDensa = 192.0;
    return nativo->largura * kMmPorPolegada / m.larguraMm >= kPppDensa ? 2.0 : 1.0;
  }

  int Monitor::larguraLogica() const {
    const Modo* m = modoAtual();
    return m == nullptr || escala <= 0.0 ? 0 : static_cast<int>(std::lround(m->largura / escala));
  }

  int Monitor::alturaLogica() const {
    const Modo* m = modoAtual();
    return m == nullptr || escala <= 0.0 ? 0 : static_cast<int>(std::lround(m->altura / escala));
  }

  std::vector<Monitor> lerWlrRandr(std::string_view texto) {
    std::vector<Monitor> out;
    bool emModos = false;
    std::size_t i = 0;
    while (i <= texto.size()) {
      auto fim = texto.find('\n', i);
      if (fim == std::string_view::npos) {
        fim = texto.size();
      }
      const std::string_view linha = texto.substr(i, fim - i);
      i = fim + 1;
      if (linha.empty() || aparar(linha).empty()) {
        continue;
      }
      if (linha[0] != ' ' && linha[0] != '\t') {
        // cabeçalho: NOME "descrição (NOME)"
        Monitor m;
        const auto sp = linha.find(' ');
        m.nome = std::string(linha.substr(0, sp));
        const auto a = linha.find('"');
        const auto b = linha.rfind('"');
        if (a != std::string_view::npos && b > a) {
          std::string d(linha.substr(a + 1, b - a - 1));
          const std::string sufixo = " (" + m.nome + ")";
          if (d.size() >= sufixo.size() && d.compare(d.size() - sufixo.size(), sufixo.size(), sufixo) == 0) {
            d.resize(d.size() - sufixo.size());
          }
          m.descricao = d;
        }
        out.push_back(std::move(m));
        emModos = false;
        continue;
      }
      if (out.empty()) {
        continue;
      }
      Monitor& m = out.back();
      const std::string t = aparar(linha);
      if (emModos && linha.size() > 2 && linha[2] == ' ') {
        Modo modo;
        if (lerModo(t, modo)) {
          const auto igual = std::ranges::find_if(m.modos, [&](const Modo& o) { return mesmoModo(o, modo); });
          if (igual == m.modos.end()) {
            m.modos.push_back(modo);
          } else {
            // o mesmo modo listado duas vezes: vale o marcador que existir em qualquer uma
            igual->atual = igual->atual || modo.atual;
            igual->preferido = igual->preferido || modo.preferido;
          }
        }
        continue;
      }
      emModos = false;
      if (comecaCom(t, "Enabled:")) {
        m.ativo = t.find("yes") != std::string::npos;
      } else if (comecaCom(t, "Physical size:")) {
        std::sscanf(t.c_str(), "Physical size: %dx%d", &m.larguraMm, &m.alturaMm);
      } else if (comecaCom(t, "Modes:")) {
        emModos = true;
      } else if (comecaCom(t, "Position:")) {
        std::sscanf(t.c_str(), "Position: %d,%d", &m.x, &m.y);
      } else if (comecaCom(t, "Scale:")) {
        m.escala = std::strtod(aparar(std::string_view(t).substr(6)).c_str(), nullptr);
        if (m.escala <= 0.0) {
          m.escala = 1.0;
        }
      }
    }
    return out;
  }

  std::vector<std::pair<int, int>> resolucoes(const Monitor& m) {
    std::vector<std::pair<int, int>> out;
    for (const auto& modo : m.modos) {
      const std::pair<int, int> r{modo.largura, modo.altura};
      if (std::ranges::find(out, r) == out.end()) {
        out.push_back(r);
      }
    }
    std::ranges::sort(out, [](const auto& a, const auto& b) {
      return a.first != b.first ? a.first > b.first : a.second > b.second;
    });
    return out;
  }

  std::vector<double> taxas(const Monitor& m, int largura, int altura) {
    std::vector<double> out;
    for (const auto& modo : m.modos) {
      if (modo.largura == largura && modo.altura == altura) {
        out.push_back(modo.hz);
      }
    }
    std::ranges::sort(out, std::greater<>());
    return out;
  }

  double maiorTaxa(const Monitor& m, int largura, int altura) {
    const auto t = taxas(m, largura, altura);
    return t.empty() ? 0.0 : t.front();
  }

  std::string rotuloResolucao(int largura, int altura) {
    return std::to_string(largura) + " × " + std::to_string(altura);
  }

  std::string rotuloTaxa(double hz) {
    // 59.94 vira "59,94 Hz"; 60.000 vira "60 Hz" (vírgula decimal, como no resto da tela)
    char b[32];
    if (std::abs(hz - std::round(hz)) < 0.005) {
      std::snprintf(b, sizeof b, "%d Hz", static_cast<int>(std::lround(hz)));
    } else {
      std::snprintf(b, sizeof b, "%.2f Hz", hz);
      for (char* p = b; *p != 0; ++p) {
        if (*p == '.') {
          *p = ',';
        }
      }
    }
    return b;
  }

  std::string rotuloEscala(double escala) { return std::to_string(static_cast<int>(std::lround(escala * 100.0))) + "%"; }

  const std::vector<double>& escalasOferecidas() {
    static const std::vector<double> e{1.0, 1.25, 1.5, 2.0};
    return e;
  }

} // namespace norvald::telas
