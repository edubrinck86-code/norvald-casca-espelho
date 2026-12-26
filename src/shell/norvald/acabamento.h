#pragma once

// Norvald OS (14/12/2026): o acabamento v2 aprovado (docs/os/prototipo-noctalia-v2.html), em estilos prontos.
// Tudo é desenho por fórmula (SDF), sem passada de desfoque: ele pediu efeito sem perder a leveza.

#include "render/core/render_styles.h"

namespace norvald::acabamento {

  // sombra de longe, além da sombra de contato da Noctalia (12 px): o painel "flutua" em vez de ter borrão embaixo
  inline constexpr float kSombraLongeSuavidade = 34.0F;
  inline constexpr float kSombraLongeDescida = 16.0F;
  // quanto a superfície do painel precisa crescer para a sombra de longe não ser cortada
  inline constexpr int kSombraLongeLados = 36;
  inline constexpr int kSombraLongeBaixo = 52;

  [[nodiscard]] RoundedRectStyle sombraLonge(const Radii& raio);

  // reflexo do vidro: luz de cima que some antes da metade (o grão e a luz do canto ficaram de fora: pedem textura)
  [[nodiscard]] RoundedRectStyle brilhoVidro(const Radii& raio);

  // ligado (Wi-Fi, chaves): degradê cobre (v4) com luz por dentro, em vez de cor chapada
  [[nodiscard]] RoundedRectStyle ligado(const Radii& raio);

  // (v4, 21/12: o nome ficou, mas o tom agora é cobre escurecido; o verde-escuro só marca sucesso.)
  // 14/12, ele: "o verde dos botões tá muito cru". O destaque vem do papel de parede (m3), que escolhe o tom mais
  // vivo; aqui ele é misturado ao verde escuro do protótipo (color-mix 78% com #1d3a2b) e vira degradê.
  [[nodiscard]] Color verdeFosco(float alpha = 1.0F);
  // quadro do ícone ligado (.rp-tog.on .q da v2): de cima um pouco mais claro, embaixo mais fundo
  [[nodiscard]] RoundedRectStyle quadroLigado(const Radii& raio);

} // namespace norvald::acabamento
