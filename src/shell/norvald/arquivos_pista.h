#pragma once

// 24/12/2026: o chão onde ficam as fichas do Arquivos. Monta o que está à vista na hora e uma folga acima e abaixo
// aos poucos (pedido dele: "um pouco mais das visíveis, pra rolagem rápida não travar"). Ficha montada fica
// guardada e medida: a casca não guarda layout, e remedir centenas a cada quadro era parte do travamento.

#include "render/scene/node.h"
#include "shell/norvald/arquivos_grade.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace norvald {

  class ArquivosPista : public Node {
  public:
    struct Receita {
      int total = 0;
      float itemLargura = 0.0F; // 0: lista
      float itemAltura = 1.0F;
      float vao = 0.0F;
      // tudo que muda a aparência ou o clique da ficha; chave igual, ficha reaproveitada
      std::function<std::string(int)> chave;
      std::function<std::unique_ptr<Node>(int)> criar;
    };
    struct Ficha {
      Node* no = nullptr;
      std::string chave;
    };

    static constexpr float kFolgaTelas = 3.0F;

    void setReceita(Receita receita);
    // topo e base da vista, medidos dentro da pista. Verdadeiro: ainda falta folga, chamar de novo no próximo quadro.
    bool organizar(Renderer& renderer, float topo, float base,
                   std::chrono::microseconds paraFolga = std::chrono::milliseconds(6));
    // a rolagem já comeu metade da folga
    [[nodiscard]] bool precisaOrganizar(float topo, float base) const;
    // a miniatura deste item chegou: refaz só a ficha dele
    void esquecer(int indice);

    [[nodiscard]] const ArquivosGrade& grade() const noexcept { return m_grade; }
    [[nodiscard]] const std::map<int, Ficha>& fichas() const noexcept { return m_fichas; }

  private:
    void doLayout(Renderer& renderer) override;
    LayoutSize doMeasure(Renderer& renderer, const LayoutConstraints& constraints) override;
    void doArrange(Renderer& renderer, const LayoutRect& rect) override;
    [[nodiscard]] ArquivosGrade gradePara(float largura) const;
    void montar(Renderer& renderer, int indice);
    void dispor(Renderer& renderer, int indice, Node& no) const;

    Receita m_receita;
    ArquivosGrade m_grade;
    std::map<int, Ficha> m_fichas;
    bool m_conferir = false;
  };

} // namespace norvald
