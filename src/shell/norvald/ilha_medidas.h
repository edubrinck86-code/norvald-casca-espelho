#pragma once

// 21/12/2026 (v4, U2): medidas da ilha espiada (protótipo: 780×200, canto 26, cartões de canto 14 = 26 − 12).
// Perto da ilha, porque a divisão da largura entre os três cartões tem de somar certo (testada).

#include <array>

namespace norvald::ilha {

  inline constexpr float kLargura = 780.0F;
  inline constexpr float kAlturaTotal = 222.0F;  // com a faixa da hora no alto; +12 em 22/12 para a barra do Tocando
  inline constexpr float kAlturaCabeca = 54.0F;  // faixa da hora · data · clima + 10 de respiro até os cartões (22/12, ele)
  inline constexpr float kMargem = 12.0F;        // e::e3: painel 26 − 12 = cartão 14
  inline constexpr float kVao = 8.0F;            // e::e2 entre cartões
  inline constexpr float kPesos[3] = {1.2F, 1.1F, 1.0F}; // Próximo | Tocando | Avisos

  // A ponte do painel com a barra: com `true` o painel cobre a pílula (precisa do patch do PanelManager descrito em
  // INTEGRACAO-U2.md) e desenha a própria faixa da hora no alto; com `false` ele nasce logo abaixo da pílula,
  // só com os cartões. Começa `false`: funciona sem tocar no PanelManager.
  inline constexpr bool kCobreABarra = true; // 22/12: o patch do PanelManager entrou (cobreAIlha)

  // Largura de cada cartão: o que sobra da largura interna depois dos vãos, dividido pelos pesos.
  constexpr std::array<float, 3> largurasDosCartoes(float larguraPainel = kLargura) {
    const float util = larguraPainel - 2.0F * kMargem - 2.0F * kVao;
    const float soma = kPesos[0] + kPesos[1] + kPesos[2];
    return {util * kPesos[0] / soma, util * kPesos[1] / soma, util * kPesos[2] / soma};
  }

  constexpr float alturaDoPainel(bool comCabeca) {
    return comCabeca ? kAlturaTotal : kAlturaTotal - kAlturaCabeca; // 222 ou 168
  }

  constexpr float alturaDosCartoes(bool comCabeca) {
    return comCabeca ? kAlturaTotal - kAlturaCabeca - kMargem : kAlturaTotal - kAlturaCabeca - 2.0F * kMargem;
  }

} // namespace norvald::ilha
