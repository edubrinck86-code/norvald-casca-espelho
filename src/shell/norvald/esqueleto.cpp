#include "shell/norvald/esqueleto.h"

#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"

namespace norvald {

  namespace e = estilo;

  std::unique_ptr<Node> esqueletoLista(int n, float s) {
    auto col = ui::column({.align = FlexAlign::Stretch, .gap = norvald::estilo::rBloco * s, .paddingV = norvald::estilo::rGrupo * s});
    for (int i = 0; i < n; ++i) {
      // larguras que variam um pouco, para não parecer uma grade de tijolos
      const float frac = (i % 3 == 0) ? 0.78F : (i % 3 == 1 ? 0.62F : 0.70F);
      col->addChild(ui::row(
          {.align = FlexAlign::Center, .gap = norvald::estilo::rGrupo * s},
          ui::box({.width = 14 * s, .height = 14 * s, .configure = [s](Box& b) {
                     b.setStyle(RoundedRectStyle{.fill = e::fioCor(0.07F, 0.08F), .radius = Radii(7 * s)});
                   }}),
          ui::column({.align = FlexAlign::Start, .gap = norvald::estilo::rGrupo * s, .flexGrow = 1.0F},
                     ui::box({.width = 220 * frac * s, .height = 10 * s, .configure = [s](Box& b) {
                                b.setStyle(RoundedRectStyle{.fill = e::fioCor(0.08F, 0.10F), .radius = Radii(5 * s)});
                              }}),
                     ui::box({.width = 120 * frac * s, .height = 8 * s, .configure = [s](Box& b) {
                                b.setStyle(RoundedRectStyle{.fill = e::fioCor(0.05F, 0.06F), .radius = Radii(4 * s)});
                              }}))));
    }
    return col;
  }

} // namespace norvald
