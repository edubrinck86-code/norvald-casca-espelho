#pragma once

// Norvald: o nosso padrão visual sobre os componentes deles (norvald-distro/docs/os/v4). Só aparência; nenhuma função
// muda. Tudo sai dos papéis do tema, então acompanha qualquer tema escolhido; só o aro é fixo, sempre cobre.
// A mesma pasta lib/ui serve ao Noctalia e ao Luciole: mudar aqui muda os dois.

#include "ui/palette.h"

namespace norvald::estilo {

  // hora, datas grandes e nome de painel; o resto fica na letra do sistema
  inline constexpr const char* kLetraTitulo = "Libre Caslon Text";

  // fio de 1 px em volta do que flutua
  inline ColorSpec aro() noexcept { return fixedColorSpec(rgba(0.784F, 0.514F, 0.310F, 0.38F)); }

  // botão comum: um degrau acima da superfície onde está, com fio; o passar do mouse sobe mais um
  inline ColorSpec degrau() noexcept { return colorSpecFromRole(ColorRole::OnSurface, 0.08F); }
  inline ColorSpec degrauAlto() noexcept { return colorSpecFromRole(ColorRole::OnSurface, 0.14F); }
  inline ColorSpec fio() noexcept { return colorSpecFromRole(ColorRole::OnSurface, 0.12F); }
  inline ColorSpec fioForte() noexcept { return colorSpecFromRole(ColorRole::OnSurface, 0.24F); }

  inline ColorSpec tinta() noexcept { return colorSpecFromRole(ColorRole::OnSurface); }
  inline ColorSpec tintaCalma() noexcept { return colorSpecFromRole(ColorRole::OnSurfaceVariant); }
  // linha que explica, embaixo do nome grande
  inline ColorSpec tintaFraca() noexcept { return colorSpecFromRole(ColorRole::OnSurfaceVariant, 0.74F); }
  inline ColorSpec tintaApagada() noexcept { return colorSpecFromRole(ColorRole::OnSurface, 0.45F); }

  // escolhido: véu do destaque com fio, e o texto continua legível (no deles era destaque cheio)
  inline ColorSpec escolhido() noexcept { return colorSpecFromRole(ColorRole::Primary, 0.24F); }
  inline ColorSpec escolhidoFio() noexcept { return colorSpecFromRole(ColorRole::Primary, 0.42F); }

  // cartão: no claro, papel mais claro que a janela; no escuro, um degrau de luz
  inline ColorSpec cartao(float alpha = 1.0F) noexcept {
    ColorSpec cor = colorSpecFromRole(ColorRole::Surface, alpha);
    cor.lighten = 0.08F;
    cor.lightenOnLight = 0.50F;
    return cor;
  }

  // o mesmo tom, mais claro: o passar do mouse do botão principal
  inline ColorSpec clarear(ColorRole papel, float quanto = 0.18F) noexcept {
    ColorSpec cor = colorSpecFromRole(papel);
    cor.lighten = quanto;
    return cor;
  }

} // namespace norvald::estilo
