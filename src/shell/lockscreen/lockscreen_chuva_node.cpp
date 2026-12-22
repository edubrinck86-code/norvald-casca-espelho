#include "shell/lockscreen/lockscreen_chuva_node.h"

#include "render/backend/render_backend.h"
#include "render/core/render_styles.h"
#include "shell/norvald/norvald_estilo.h"

#include <algorithm>

namespace lockscreen {

  namespace {
    // Protótipo: gota rgba(236,227,211,.55) em canvas a .55 com "screen". Normal blend: ~.30 na gota, ~.14 no rastro.
    constexpr float kAlfaGota = 0.30F;
    constexpr float kAlfaRastro = 0.14F;
  } // namespace

  void LockscreenChuvaNode::draw(RenderBackend& backend, const CustomDrawContext& context) const {
    const Color tinta = norvald::estilo::rgb(0xefe6d4);
    const float sw = context.surfaceWidth;
    const float sh = context.surfaceHeight;

    for (const Gota& gota : m_chuva.gotas()) {
      const float rastro = ChuvaVidro::comprimentoRastro(gota);
      if (rastro >= 2.0F) {
        const float larg = std::max(1.0F, gota.raio * 0.8F);
        const float topo = std::max(gota.cauda, -larg);
        const float fim = std::min(gota.y, m_chuva.altura());
        if (fim > topo) {
          const Color transparente = rgba(tinta.r, tinta.g, tinta.b, 0.0F);
          const Color fundo = rgba(tinta.r, tinta.g, tinta.b, kAlfaRastro * context.opacity);
          RoundedRectStyle estilo{
              .fill = fundo,
              .fillMode = FillMode::LinearGradient,
              .gradientDirection = GradientDirection::Vertical,
              .gradientStops = {{{.position = 0.0F, .color = transparente},
                                 {.position = 1.0F, .color = fundo},
                                 {.position = 1.0F, .color = fundo},
                                 {.position = 1.0F, .color = fundo}}},
              .radius = larg * 0.5F,
              .softness = 1.0F,
          };
          backend.drawRect(
              sw, sh, larg, fim - topo, estilo, context.transform * Mat3::translation(gota.x - larg * 0.5F, topo)
          );
        }
      }
      if (gota.caiu || gota.y + gota.raio < 0.0F) {
        continue;
      }
      const float lado = gota.raio * 2.0F;
      RoundedRectStyle estilo{
          .fill = rgba(tinta.r, tinta.g, tinta.b, kAlfaGota * context.opacity),
          .fillMode = FillMode::Solid,
          .radius = gota.raio,
          .softness = std::max(1.0F, gota.raio * 0.8F), // borda macia no lugar do brilho radial do protótipo
      };
      backend.drawRect(
          sw, sh, lado, lado * 1.25F, estilo,
          context.transform * Mat3::translation(gota.x - gota.raio, gota.y - gota.raio * 1.25F)
      );
    }
  }

} // namespace lockscreen
