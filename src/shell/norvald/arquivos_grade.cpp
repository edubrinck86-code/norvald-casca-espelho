#include "shell/norvald/arquivos_grade.h"

#include <algorithm>
#include <cmath>

namespace norvald {

  ArquivosGrade::ArquivosGrade(int total, float larguraTotal, float itemLargura, float itemAltura, float vao)
      : m_total(std::max(0, total)), m_altura(std::max(1.0F, itemAltura)) {
    if (itemLargura <= 0.0F) {
      m_largura = std::max(0.0F, larguraTotal);
      return;
    }
    m_largura = itemLargura;
    m_vaoX = m_vaoY = std::max(0.0F, vao);
    m_colunas = std::max(1, static_cast<int>(std::floor((larguraTotal + m_vaoX + 0.01F) / (itemLargura + m_vaoX))));
  }

  float ArquivosGrade::alturaTotal() const noexcept {
    if (m_total == 0) return 0.0F;
    const int linhas = (m_total + m_colunas - 1) / m_colunas;
    return static_cast<float>(linhas) * (m_altura + m_vaoY) - m_vaoY;
  }

  ArquivosGrade::Retangulo ArquivosGrade::item(int indice) const noexcept {
    return {.x = static_cast<float>(indice % m_colunas) * (m_largura + m_vaoX),
            .y = static_cast<float>(indice / m_colunas) * (m_altura + m_vaoY),
            .largura = m_largura,
            .altura = m_altura};
  }

  ArquivosGrade::Faixa ArquivosGrade::entre(float topo, float base) const noexcept {
    if (m_total == 0 || base <= topo || base <= 0.0F || topo >= alturaTotal()) return {};
    const float passo = m_altura + m_vaoY;
    const int linhas = (m_total + m_colunas - 1) / m_colunas;
    const int primeira = std::clamp(static_cast<int>(std::floor(std::max(0.0F, topo) / passo)), 0, linhas - 1);
    const int depois = std::clamp(static_cast<int>(std::ceil(std::min(base, alturaTotal()) / passo)), primeira + 1, linhas);
    return {.inicio = primeira * m_colunas, .fim = std::min(m_total, depois * m_colunas)};
  }

  std::set<int> ArquivosGrade::tocados(float esq, float topo, float dir, float base) const {
    std::set<int> r;
    const Faixa f = entre(topo, base);
    for (int i = f.inicio; i < f.fim; ++i) {
      const auto q = item(i);
      if (q.x < dir && q.x + q.largura > esq && q.y < base && q.y + q.altura > topo) r.insert(i);
    }
    return r;
  }

} // namespace norvald
