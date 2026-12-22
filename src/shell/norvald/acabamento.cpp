#include "shell/norvald/acabamento.h"

#include "render/core/color.h"
#include "ui/palette.h"

namespace norvald::acabamento {

  namespace {
    // 22/12: a cor do tema, como em toda a casca (era o cobre fixo: volume e toggles não seguiam a escolha)
    Color destaqueDoTema() { return colorForRole(ColorRole::Primary); }
  } // namespace

  RoundedRectStyle sombraLonge(const Radii& raio) {
    return RoundedRectStyle{
        // no claro a sombra pesa menos: sobre papel, 0,34 vira mancha
        .fill = rgba(0.0F, 0.0F, 0.0F, isLightPalette() ? 0.18F : 0.34F),
        .fillMode = FillMode::Solid,
        .radius = raio,
        .softness = kSombraLongeSuavidade,
        .outerShadow = true,
        .shadowCutoutOffsetY = kSombraLongeDescida,
    };
  }

  RoundedRectStyle brilhoVidro(const Radii& raio) {
    return RoundedRectStyle{
        .fillMode = FillMode::LinearGradient,
        .gradientDirection = GradientDirection::Vertical,
        .gradientStops = {{{.position = 0.0F, .color = rgba(1.0F, 1.0F, 1.0F, 0.075F)},
                           {.position = 0.03F, .color = rgba(1.0F, 1.0F, 1.0F, 0.055F)},
                           {.position = 0.34F, .color = rgba(1.0F, 1.0F, 1.0F, 0.012F)},
                           {.position = 0.60F, .color = rgba(1.0F, 1.0F, 1.0F, 0.0F)}}},
        .radius = raio,
    };
  }

  RoundedRectStyle ligado(const Radii& raio) {
    // cobre clareado em cima e escurecido embaixo, em alfa sobre o vidro (v4: antes era o musgo do tema).
    const Color base = destaqueDoTema();
    const auto tom = [&](const Color& alvo, float t, float a) {
      Color c = lerpColor(base, alvo, t);
      c.a = a;
      return c;
    };
    const Color branco = rgba(1.0F, 1.0F, 1.0F, 1.0F);
    const Color escuro = rgba(0.0F, 0.0F, 0.0F, 1.0F);
    return RoundedRectStyle{
        .border = tom(base, 0.0F, 0.28F),
        .fillMode = FillMode::LinearGradient,
        .gradientDirection = GradientDirection::Vertical,
        .gradientStops = {{{.position = 0.0F, .color = tom(branco, 0.2F, 0.36F)},
                           {.position = 0.06F, .color = tom(branco, 0.2F, 0.32F)},
                           {.position = 0.70F, .color = tom(escuro, 0.25F, 0.22F)},
                           {.position = 1.0F, .color = tom(escuro, 0.25F, 0.20F)}}},
        .radius = raio,
        .borderWidth = 1.0F,
    };
  }

  namespace {
    constexpr Color kVerdeEscuro = rgba(36.0F / 255.0F, 23.0F / 255.0F, 15.0F / 255.0F, 1.0F); // #24170f (nome antigo; é o marrom escuro)
    constexpr Color kLuz = rgba(1.0F, 1.0F, 1.0F, 1.0F);
  } // namespace

  Color verdeFosco(float alpha) {
    Color c = lerpColor(destaqueDoTema(), kVerdeEscuro, 0.22F);
    c.a = alpha;
    return c;
  }

  RoundedRectStyle quadroLigado(const Radii& raio) {
    const Color base = verdeFosco();
    return RoundedRectStyle{
        .fillMode = FillMode::LinearGradient,
        .gradientDirection = GradientDirection::Vertical,
        .gradientStops = {{{.position = 0.0F, .color = lerpColor(base, kLuz, 0.16F)},
                           {.position = 0.08F, .color = lerpColor(base, kLuz, 0.08F)},
                           {.position = 0.55F, .color = base},
                           {.position = 1.0F, .color = lerpColor(base, kVerdeEscuro, 0.22F)}}},
        .radius = raio,
    };
  }

} // namespace norvald::acabamento
