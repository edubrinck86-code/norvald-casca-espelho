#include "shell/norvald/plano_telas.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace norvald::telas {

  namespace {

    int logico(int px, double escala) { return escala <= 0.0 ? px : static_cast<int>(std::lround(px / escala)); }

  } // namespace

  std::vector<SaidaKanshi> planejar(const std::vector<Monitor>& atuais, const Mudanca& mudanca) {
    std::vector<const Monitor*> ordem;
    for (const auto& m : atuais) {
      if (m.ativo && m.modoAtual() != nullptr && m.interno()) {
        ordem.push_back(&m);
      }
    }
    for (const auto& m : atuais) {
      if (m.ativo && m.modoAtual() != nullptr && !m.interno()) {
        ordem.push_back(&m);
      }
    }
    if (ordem.empty()) {
      return {};
    }

    std::vector<SaidaKanshi> saidas;
    for (const Monitor* m : ordem) {
      SaidaKanshi s;
      s.nome = m->nome;
      s.escala = m->escala;
      const Modo* modo = m->modoAtual();
      s.largura = modo->largura;
      s.altura = modo->altura;
      s.hz = modo->hz;
      if (m->nome == mudanca.nome) {
        if (mudanca.escala) {
          s.escala = *mudanca.escala;
        }
        if (mudanca.resolucao) {
          s.largura = mudanca.resolucao->first;
          s.altura = mudanca.resolucao->second;
          s.hz = maiorTaxa(*m, s.largura, s.altura);
        }
        if (mudanca.hz) {
          const auto t = taxas(*m, s.largura, s.altura);
          const bool existe = std::ranges::any_of(t, [&](double h) { return std::abs(h - *mudanca.hz) < 0.005; });
          s.hz = existe ? *mudanca.hz : (t.empty() ? s.hz : t.front());
        }
      }
      saidas.push_back(std::move(s));
    }

    Lado lado = Lado::Direita;
    if (mudanca.lado) {
      lado = *mudanca.lado;
    } else if (ordem.size() > 1) {
      lado = ladoAtual({ordem[0]->x, ordem[0]->y, ordem[0]->larguraLogica(), ordem[0]->alturaLogica()},
                       {ordem[1]->x, ordem[1]->y, ordem[1]->larguraLogica(), ordem[1]->alturaLogica()});
    }
    std::vector<std::pair<int, int>> externos;
    for (std::size_t i = 1; i < saidas.size(); ++i) {
      externos.emplace_back(logico(saidas[i].largura, saidas[i].escala), logico(saidas[i].altura, saidas[i].escala));
    }
    const auto pos = disposicao(logico(saidas[0].largura, saidas[0].escala), logico(saidas[0].altura, saidas[0].escala),
                                externos, lado);
    for (std::size_t i = 0; i < saidas.size(); ++i) {
      saidas[i].x = pos[i].x;
      saidas[i].y = pos[i].y;
    }
    return saidas;
  }

  std::string nomeDoPerfil(const std::vector<SaidaKanshi>& saidas) {
    std::string n = "norvald";
    for (const auto& s : saidas) {
      n += '_';
      for (const char c : s.nome) {
        n += (std::isalnum(static_cast<unsigned char>(c)) || c == '-') ? c : '-';
      }
    }
    return n;
  }

  std::vector<PerfilKanshi> perfisDoPlano(const std::vector<SaidaKanshi>& plano, bool temInterno) {
    std::vector<PerfilKanshi> out;
    if (plano.empty()) {
      return out;
    }
    out.push_back({.nome = nomeDoPerfil(plano), .saidas = plano, .exec = {}});
    if (temInterno && plano.size() > 1) {
      SaidaKanshi so = plano.front();
      so.x = 0;
      so.y = 0;
      out.push_back({.nome = nomeDoPerfil({so}), .saidas = {so}, .exec = {}});
    }
    return out;
  }

} // namespace norvald::telas
