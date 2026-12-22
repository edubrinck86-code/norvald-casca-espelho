#pragma once

#include "config/config_service.h"
#include "config/config_types.h"
#include "shell/norvald/acabamento.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/palette.h"
#include "ui/surface_shadow.h"

#include <algorithm>
#include <cstdint>

// Sizing and styling shared by the panel surfaces: PanelManager's single active
// panel and PersistentPanelHost's long-lived ones.
namespace shell::panel_surface {

  // Extra margin around the shadow bleed. The shadow is drawn inside the surface,
  // so a surface sized to the bleed alone clips its own outermost falloff row.
  inline constexpr std::int32_t kShadowSafetyPadding = 2;

  inline surface_shadow::Bleed bleed(bool hasDecoration, const ShadowStyle& shadow) noexcept {
    auto out = surface_shadow::bleed(hasDecoration, shadow);
    if (surface_shadow::enabled(hasDecoration, shadow)) {
      out.left += kShadowSafetyPadding;
      out.right += kShadowSafetyPadding;
      out.up += kShadowSafetyPadding;
      out.down += kShadowSafetyPadding;
    }
    // Norvald (14/12): a sombra de longe do acabamento v2 passa da sombra de contato; a superfície cresce para não
    // cortá-la (a área de clique continua só o painel)
    if (hasDecoration) {
      out.left = std::max<std::int32_t>(out.left, norvald::acabamento::kSombraLongeLados);
      out.right = std::max<std::int32_t>(out.right, norvald::acabamento::kSombraLongeLados);
      out.down = std::max<std::int32_t>(out.down, norvald::acabamento::kSombraLongeBaixo);
      out.up = std::max<std::int32_t>(out.up, norvald::acabamento::kSombraLongeLados - static_cast<std::int32_t>(norvald::acabamento::kSombraLongeDescida));
    }
    return out;
  }

  inline std::uint32_t surfaceExtent(std::uint32_t contentSize, std::int32_t before, std::int32_t after) noexcept {
    const auto total =
        static_cast<std::int64_t>(contentSize) + static_cast<std::int64_t>(before) + static_cast<std::int64_t>(after);
    return static_cast<std::uint32_t>(std::max<std::int64_t>(1, total));
  }

  inline float contentScale(const ConfigService* configService) noexcept {
    if (configService == nullptr) {
      return 1.0F;
    }
    return std::max(0.1F, configService->config().accessibility.uiScale);
  }

  inline float backgroundOpacity(const ConfigService* configService) noexcept {
    const auto mode =
        configService != nullptr ? configService->config().shell.panel.transparencyMode : PanelTransparencyMode::Solid;
    return detachedPanelBackgroundOpacityForTransparencyMode(mode);
  }

  // 22/12: canto único de painel (era o radiusXl de 12; cada painel nosso tinha o seu)
  inline float cornerRadius(float scale) noexcept { return norvald::estilo::raioPainel * scale; }

  inline ColorSpec borderColor(const ConfigService* configService, float panelBackgroundOpacity) noexcept {
    // border_color = "primary" quer dizer o aro da casca, igual ao das telas que desenham o próprio vidro
    if (configService != nullptr && configService->config().shell.panel.borderColor.role == ColorRole::Primary) {
      return norvald::estilo::aro();
    }
    const ColorSpec spec = configService != nullptr ? configService->config().shell.panel.borderColor
                                                    : colorSpecFromRole(ColorRole::OutlineVariant);
    return scaleAlpha(spec, panelBackgroundOpacity);
  }

  inline float borderWidth(const ConfigService* configService) noexcept {
    if (configService == nullptr) {
      return Style::borderWidth;
    }
    return std::max(0.0F, configService->config().shell.panel.borderWidth);
  }

  inline float cardOpacity(const ConfigService* configService, float panelBackgroundOpacity) noexcept {
    const auto mode =
        configService != nullptr ? configService->config().shell.panel.transparencyMode : PanelTransparencyMode::Solid;
    return panelCardOpacityForTransparencyMode(mode, panelBackgroundOpacity);
  }

} // namespace shell::panel_surface
