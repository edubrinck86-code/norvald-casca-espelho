#include "shell/norvald/agenda_geometria.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>

namespace norvald::agenda {

  std::vector<Coluna> colunasSimultaneas(std::span<const Trecho> trechos, int minimo) {
    std::vector<Coluna> saida(trechos.size());
    std::vector<std::size_t> ordem(trechos.size());
    std::iota(ordem.begin(), ordem.end(), std::size_t{0});
    std::ranges::stable_sort(ordem, [&](std::size_t a, std::size_t b) {
      if (trechos[a].inicio != trechos[b].inicio) {
        return trechos[a].inicio < trechos[b].inicio;
      }
      return trechos[a].fim > trechos[b].fim;
    });

    std::vector<std::size_t> grupo;
    std::vector<int> fimDaColuna;
    int fimDoGrupo = -1;
    const auto fechar = [&] {
      for (const auto i : grupo) {
        saida[i].total = static_cast<int>(fimDaColuna.size());
      }
      grupo.clear();
      fimDaColuna.clear();
    };
    for (const auto i : ordem) {
      const int ini = trechos[i].inicio;
      const int fim = std::max(trechos[i].fim, ini + minimo);
      if (!grupo.empty() && ini >= fimDoGrupo) {
        fechar();
        fimDoGrupo = -1;
      }
      auto livre = std::ranges::find_if(fimDaColuna, [&](int f) { return f <= ini; });
      if (livre == fimDaColuna.end()) {
        fimDaColuna.push_back(fim);
        saida[i].coluna = static_cast<int>(fimDaColuna.size()) - 1;
      } else {
        *livre = fim;
        saida[i].coluna = static_cast<int>(livre - fimDaColuna.begin());
      }
      grupo.push_back(i);
      fimDoGrupo = std::max(fimDoGrupo, fim);
    }
    fechar();
    return saida;
  }

  std::vector<int> faixasDeBarras(std::span<const Barra> barras) {
    std::vector<std::size_t> ordem(barras.size());
    std::iota(ordem.begin(), ordem.end(), std::size_t{0});
    std::ranges::stable_sort(ordem, [&](std::size_t a, std::size_t b) {
      if (barras[a].primeiro != barras[b].primeiro) {
        return barras[a].primeiro < barras[b].primeiro;
      }
      return barras[a].ultimo > barras[b].ultimo;
    });
    std::vector<int> saida(barras.size());
    std::vector<int> ocupadoAte;
    for (const auto i : ordem) {
      auto livre = std::ranges::find_if(ocupadoAte, [&](int u) { return u < barras[i].primeiro; });
      if (livre == ocupadoAte.end()) {
        saida[i] = static_cast<int>(ocupadoAte.size());
        ocupadoAte.push_back(barras[i].ultimo);
      } else {
        saida[i] = static_cast<int>(livre - ocupadoAte.begin());
        *livre = barras[i].ultimo;
      }
    }
    return saida;
  }

  float yDoMinuto(int minuto, float alturaHora) noexcept { return static_cast<float>(minuto) / 60.0F * alturaHora; }

  int minutoDoY(float y, float alturaHora) noexcept {
    if (alturaHora <= 0.0F) {
      return 0;
    }
    return std::clamp(static_cast<int>(std::floor(y / alturaHora * 60.0F)), 0, kMinutosDoDia);
  }

  int arredondar(int minuto, int passo) noexcept {
    const int m = minuto >= 0 ? (minuto + passo / 2) / passo : -((-minuto + passo / 2) / passo);
    return m * passo;
  }

  int arredondarAbaixo(int minuto, int passo) noexcept {
    return (minuto >= 0 ? minuto / passo : -((-minuto + passo - 1) / passo)) * passo;
  }

  Trecho arrastoCriar(int apertado, int solto) noexcept {
    int a = arredondarAbaixo(apertado);
    int b = arredondar(solto);
    if (b <= a) {
      // para cima: a célula apertada continua dentro
      const int fim = a + kPasso;
      a = std::min(a, b);
      b = fim;
    }
    a = std::clamp(a, 0, kMinutosDoDia - kPasso);
    return {a, std::clamp(b, a + kPasso, kMinutosDoDia)};
  }

  Trecho arrastoMover(Trecho t, int delta) noexcept {
    const int duracao = t.fim - t.inicio;
    const int ini = std::clamp(arredondar(t.inicio + delta), 0, std::max(0, kMinutosDoDia - std::max(duracao, kPasso)));
    return {ini, ini + duracao};
  }

  Trecho arrastoEsticar(Trecho t, int delta) noexcept {
    const int fim = std::clamp(arredondar(t.fim + delta), t.inicio + kPasso, kMinutosDoDia);
    return {t.inicio, fim};
  }

} // namespace norvald::agenda
