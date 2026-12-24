#pragma once

// 24/12/2026: a conta de onde cada item do Arquivos fica, sem desenhar nada. A pasta de 3.000 parava a tela por
// 2 a 3 s porque montava tudo; com a posição calculada, só o que está perto da vista precisa existir.

#include <set>

namespace norvald {

  class ArquivosGrade {
  public:
    struct Retangulo {
      float x = 0.0F, y = 0.0F, largura = 0.0F, altura = 0.0F;
    };
    struct Faixa {
      int inicio = 0, fim = 0; // [inicio, fim) em itens
      bool operator==(const Faixa&) const = default;
    };

    ArquivosGrade() = default;
    // itemLargura 0: lista, um por linha na largura toda
    ArquivosGrade(int total, float larguraTotal, float itemLargura, float itemAltura, float vao);

    [[nodiscard]] int total() const noexcept { return m_total; }
    [[nodiscard]] int colunas() const noexcept { return m_colunas; }
    [[nodiscard]] float alturaTotal() const noexcept;
    [[nodiscard]] Retangulo item(int indice) const noexcept;
    // os itens das linhas que tocam o trecho [topo, base)
    [[nodiscard]] Faixa entre(float topo, float base) const noexcept;
    // laço: vale também para item que ainda não foi montado
    [[nodiscard]] std::set<int> tocados(float esq, float topo, float dir, float base) const;

    bool operator==(const ArquivosGrade&) const = default;

  private:
    int m_total = 0;
    int m_colunas = 1;
    float m_largura = 0.0F, m_altura = 0.0F, m_vaoX = 0.0F, m_vaoY = 0.0F;
  };

} // namespace norvald
