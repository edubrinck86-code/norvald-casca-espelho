#include "shell/dock/dock_items.h"

#include "config/config_service.h"
#include "compositors/compositor_platform.h"
#include "core/ui_phase.h"
#include "i18n/i18n.h"
#include "render/core/renderer.h"
#include "render/core/texture_manager.h"
#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "shell/app_icon_colorization_settings.h"
#include "shell/dock/dock_geometry.h"
#include "shell/dock/dock_instance.h"
#include "shell/dock/dock_model.h"
#include "shell/dock/icon_shadow.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/relevo.h"
#include "shell/tooltip/tooltip_manager.h"
#include "shell/tooltip/tooltip_placement.h"
#include "shell/wayland/layer_surface.h"
#include "shell/wayland/wayland_toplevels.h"
#include "system/icon_resolver.h"
#include "system/internal_app_metadata.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/palette.h"
#include "ui/style.h"
#include "ui/surface_shadow.h"
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <linux/input-event-codes.h>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

namespace {

  // Instance-count badge geometry — scales with icon size.
  constexpr float kBadgeSizeRatio = 0.30F; // fraction of icon size
  constexpr float kBadgeMinSize = 16.0F;   // minimum diameter in px
  // 25/12/2026: o ícone nosso já é desenhado como tecla e a cobre inteira; o dos outros fica solto em cima dela
  constexpr float kIconeSolto = 0.66F;
  constexpr float kRaioTecla = 0.26F;
  constexpr float kPuloPx = 15.0F;
  constexpr float kPuloMs = 620.0F;

  bool iconeNosso(const std::string& caminho) {
    return caminho.find("/icons/Norvald") != std::string::npos || caminho.find("/norvald-") != std::string::npos;
  }

  std::unique_ptr<Box> teclaDoDock(float lado) {
    return ui::box({.fill = norvald::relevo::tecla(), .radius = std::round(lado * kRaioTecla), .width = lado, .height = lado,
                    .configure = [](Box& box) { box.setBackgroundFinish(norvald::relevo::alto(0.8F)); }});
  }

  // em uso ou apertada, a tecla perde a sombra de fora e ganha a de dentro, por cima do ícone
  void afundar(shell::dock::DockItemView& item, bool afundada) {
    if (item.tecla == nullptr || item.afundada == nullptr || item.afundada->visible() == afundada) {
      return;
    }
    item.afundada->setVisible(afundada);
    item.tecla->setBackgroundFinish(afundada ? norvald::relevo::Retoque{[](RoundedRectStyle& s) { s.relief = {}; }}
                                             : norvald::relevo::alto(0.8F));
  }
  constexpr float kBadgeFontRatio = 0.72F; // font size relative to badge diameter
  constexpr float kBadgeCornerInsetX = 0.55F;
  constexpr float kBadgeCornerInsetY = 0.45F;
  constexpr float kLampada = 4.0F;
  constexpr float kLampadaEmUso = 14.0F;
  constexpr float kMinimizedIndicatorLength = 12.0F;
  constexpr float kMinimizedIndicatorThickness = 2.0F;
  constexpr float kCellPad = 6.0F;
  constexpr float kLauncherGlyphSizeRatio = 0.5F;
  constexpr float kHoverZoomLerp = 0.28F;
  constexpr float kHoverZoomReferenceFrameMs = 1000.0F / 60.0F;
  // Pointer hit padding (in item pitches) — keep generous so edge icons still magnify.
  constexpr float kHoverZoomInfluence = 2.25F;
  // Scale falloff radius — tighter than hit padding so neighbors stay closer to rest size.
  constexpr float kHoverZoomFalloffInfluence = 1.5F;
  constexpr std::int32_t kHoverZoomZScale = 100;
  constexpr auto kDragHoldDelay = std::chrono::milliseconds(300);

  float pointerMainOnRow(const DockConfig& cfg, const InputArea* area, float localX, float localY) {
    if (area == nullptr) {
      return 0.0F;
    }
    const bool vertical = shell::dock::isVerticalEdge(cfg.position);
    const float areaMain = vertical ? area->y() : area->x();
    return areaMain + (vertical ? localY : localX);
  }

  void resetDockItemDragState(shell::dock::DockInstance& instance) {
    instance.drag.holdTimer.stop();
    instance.drag = {};
  }

  void dismissDockTooltipImpl() {
    TooltipManager::instance().onHoverChange(nullptr, static_cast<zwlr_layer_surface_v1*>(nullptr), nullptr);
  }

  // v4 (21/12/2026): o ícone sobe ~4 px (para longe da borda) e acende uma luz de lareira embaixo; hover <= 90 ms.
  // Usa setTranslate, que é independente da posição/escala da ampliação do mouse, então os dois convivem.
  constexpr float kElevacaoPx = 4.0F;
  constexpr float kElevacaoMs = 90.0F;

  void aplicarElevacao(Node* iconNode, Box* luz, DockEdge edge, float t) {
    if (iconNode != nullptr) {
      float dx = 0.0F;
      float dy = 0.0F;
      shell::dock::shiftAlongEdge(edge, dx, dy, -kElevacaoPx * t); // shiftAlongEdge empurra para a borda; negativo = para dentro
      iconNode->setTranslate(dx, dy);
    }
    if (luz != nullptr) {
      luz->setOpacity(t);
    }
  }

  void animarElevacao(shell::dock::DockInstance& instance, shell::dock::DockItemView& item, bool subir) {
    if (item.luz == nullptr || item.iconNode == nullptr) {
      return;
    }
    Node* iconNode = item.iconNode;
    Box* luz = item.luz;
    const DockEdge edge = instance.config.position;
    const float de = luz->opacity();
    const float para = subir ? 1.0F : 0.0F;
    // O dono é a própria luz: se a cena for refeita, o Node cancela a animação sozinho.
    instance.animations.cancelForOwner(luz);
    instance.animations.animate(
        de, para, kElevacaoMs, Easing::EaseOutCubic,
        [iconNode, luz, edge](float t) { aplicarElevacao(iconNode, luz, edge, t); }, {}, luz
    );
  }

  void posicaoDaLuz(DockEdge edge, float iSize, float cell, float& x, float& y, float& w, float& h) {
    constexpr float espessura = 8.0F;
    const float comprimento = std::round(iSize * 0.70F);
    const float inicio = kCellPad + std::round(iSize * 0.15F);
    if (shell::dock::isVerticalEdge(edge)) {
      w = espessura;
      h = comprimento;
      x = edge == DockEdge::Left ? 1.0F : cell - espessura - 1.0F;
      y = inicio;
    } else {
      w = comprimento;
      h = espessura;
      x = inicio;
      y = edge == DockEdge::Bottom ? cell - espessura - 1.0F : 1.0F;
    }
  }

  float dockIconPeakScale(const DockConfig& cfg) {
    const float baseScale = std::max(cfg.activeScale, cfg.inactiveScale);
    const float hoverScale = cfg.magnification ? std::max(1.0F, cfg.magnificationScale) : 1.0F;
    return std::max(1.0F, baseScale * hoverScale);
  }

  int dockIconDecodeTargetSize(const DockConfig& cfg) {
    return std::max(1, static_cast<int>(std::round(static_cast<float>(cfg.iconSize) * dockIconPeakScale(cfg))));
  }

  ImageSourceOptions dockIconSourceOptions(const DockConfig& cfg) {
    return {.targetSize = cfg.iconSize, .oversample = dockIconPeakScale(cfg), .mipmap = true};
  }

  float launcherIconBaseY(const DockConfig& cfg, float iconSize) {
    (void)cfg;
    (void)iconSize;
    return kCellPad;
  }

  void applyHoverIconVisual(Node* iconNode, DockEdge edge, float baseX, float baseY, float iconSize, float scale) {
    if (iconNode == nullptr) {
      return;
    }
    iconNode->setScale(scale);
    const float shift = scale > 1.0F ? iconSize * (1.0F - scale) * 0.5F : 0.0F;
    float x = baseX;
    float y = baseY;
    shell::dock::shiftAlongEdge(edge, x, y, shift);
    iconNode->setPosition(x, y);
  }

  void applyBadgeVisual(
      Box* badge, DockEdge edge, float iconBaseX, float iconBaseY, float iconSize, float badgeSize, float iconScale
  ) {
    if (badge == nullptr) {
      return;
    }
    badge->setScale(iconScale);
    const float shift = iconScale > 1.0F ? iconSize * (1.0F - iconScale) * 0.5F : 0.0F;
    float iconX = iconBaseX;
    float iconY = iconBaseY;
    shell::dock::shiftAlongEdge(edge, iconX, iconY, shift);
    const float iconLeft = iconX + iconSize * (1.0F - iconScale) * 0.5F;
    const float iconRight = iconX + iconSize * (1.0F + iconScale) * 0.5F;
    const float iconTop = iconY + iconSize * (1.0F - iconScale) * 0.5F;
    const float iconBottom = iconY + iconSize * (1.0F + iconScale) * 0.5F;
    const float scaledBadgeSize = badgeSize * iconScale;
    // Keep the badge on the screen-interior corner so a flush dock never needs an outer-edge gap.
    const float badgeLeft = edge == DockEdge::Right ? iconLeft - scaledBadgeSize * (1.0F - kBadgeCornerInsetX)
                                                    : iconRight - scaledBadgeSize * kBadgeCornerInsetX;
    const float badgeTop = edge == DockEdge::Top ? iconBottom - scaledBadgeSize * (1.0F - kBadgeCornerInsetY)
                                                 : iconTop - scaledBadgeSize * kBadgeCornerInsetY;
    const float badgeCenterAdjust = badgeSize * (1.0F - iconScale) * 0.5F;
    badge->setPosition(badgeLeft - badgeCenterAdjust, badgeTop - badgeCenterAdjust);
  }

  void applyHoverItemVisual(
      Node* iconNode, Box* badge, DockEdge edge, float iconBaseX, float iconBaseY, float iconSize, float badgeSize,
      float scale
  ) {
    applyHoverIconVisual(iconNode, edge, iconBaseX, iconBaseY, iconSize, scale);
    applyBadgeVisual(badge, edge, iconBaseX, iconBaseY, iconSize, badgeSize, scale);
  }

  void applyShellAppIconColorization(Image* image, const ShellConfig& shell, const DockConfig& dock) {
    if (image == nullptr) {
      return;
    }
    const auto tint = effectiveShellAppIconColorizationTint(shell, dock.colorizeIcons);
    image->setAppIconColorization(tint);
    image->setSaturation(tint.has_value() ? 1.0F : dock.iconSaturation);
  }

  float itemRestCenterMain(float restMainPos, float cellMain) { return restMainPos + cellMain * 0.5F; }

  void applyItemMainOffset(InputArea* area, bool vertical, float restMain, float restCross, float offset) {
    if (area == nullptr) {
      return;
    }
    if (!vertical) {
      area->setPosition(restMain + offset, restCross);
    } else {
      area->setPosition(restCross, restMain + offset);
    }
  }

  float hoverZoomFrameLerp(float deltaMs) {
    const float clampedMs = std::clamp(deltaMs, 1.0F, 50.0F);
    return 1.0F - std::pow(1.0F - kHoverZoomLerp, clampedMs / kHoverZoomReferenceFrameMs);
  }

  bool lerpHoverMainOffset(float& current, float target, float lerpFactor) {
    if (std::abs(current - target) <= 0.25F) {
      if (current != target) {
        current = target;
        return true;
      }
      return false;
    }
    current += (target - current) * lerpFactor;
    return true;
  }

  void computeSymmetricSpreadOffsets(const std::vector<float>& scales, float iconSize, std::vector<float>& outOffsets) {
    const std::size_t count = scales.size();
    outOffsets.assign(count, 0.0F);
    if (count <= 1U) {
      return;
    }
    for (std::size_t index = 1; index < count; ++index) {
      const float pairExtra = iconSize * (scales[index - 1U] + scales[index] - 2.0F) * 0.5F;
      if (pairExtra <= 0.0F) {
        continue;
      }
      const float halfExtra = pairExtra * 0.5F;
      outOffsets[index - 1U] -= halfExtra;
      outOffsets[index] += halfExtra;
    }
  }

  void clampSpreadOffsetsToBounds(
      const std::vector<float>& restMainPos, const std::vector<float>& scales, float cellMain, float iconSize,
      float boundsMin, float boundsMax, std::vector<float>& offsets
  ) {
    if (offsets.empty() || restMainPos.size() != offsets.size() || scales.size() != offsets.size()) {
      return;
    }

    const auto restVisualMainMax = [&](std::size_t index) {
      return restMainPos[index] + cellMain * 0.5F + iconSize * scales[index] * 0.5F;
    };
    const auto restVisualMainMin = [&](std::size_t index) {
      return restMainPos[index] + cellMain * 0.5F - iconSize * scales[index] * 0.5F;
    };

    float spreadFactor = 1.0F;
    for (std::size_t index = 0; index < offsets.size(); ++index) {
      const float offset = offsets[index];
      if (std::abs(offset) <= 0.001F) {
        continue;
      }
      if (offset > 0.0F) {
        const float maxRightOffset = boundsMax - restVisualMainMax(index);
        if (maxRightOffset <= 0.0F) {
          spreadFactor = 0.0F;
        } else {
          spreadFactor = std::min(spreadFactor, maxRightOffset / offset);
        }
      } else {
        const float maxLeftOffset = boundsMin - restVisualMainMin(index);
        if (maxLeftOffset >= 0.0F) {
          spreadFactor = 0.0F;
        } else {
          spreadFactor = std::min(spreadFactor, maxLeftOffset / offset);
        }
      }
    }

    spreadFactor = std::clamp(spreadFactor, 0.0F, 1.0F);
    if (spreadFactor >= 1.0F) {
      return;
    }
    for (float& offset : offsets) {
      offset *= spreadFactor;
    }
  }

  void applyHoverZoomZIndex(InputArea* area, float scale) {
    if (area == nullptr) {
      return;
    }
    area->setZIndex(static_cast<std::int32_t>(std::lround(scale * static_cast<float>(kHoverZoomZScale))));
  }

  TooltipAnchorInsets
  scaledIconTooltipAnchor(const InputArea* area, DockEdge edge, float iconBase, float iconSize, float scale) {
    const float centerAdjust = iconSize * (1.0F - scale) * 0.5F;
    float iconX = iconBase;
    float iconY = iconBase;
    const float shift = iconSize * (1.0F - scale) * 0.5F;
    shell::dock::shiftAlongEdge(edge, iconX, iconY, shift);
    const float left = iconX + centerAdjust;
    const float top = iconY + centerAdjust;
    const float visualSize = iconSize * scale;
    return TooltipAnchorInsets{
        .top = top,
        .right = std::max(0.0F, area->width() - left - visualSize),
        .bottom = std::max(0.0F, area->height() - top - visualSize),
        .left = left,
    };
  }

  void syncHoveredTooltipAnchor(InputArea* area, const DockConfig& cfg, float iconSize, float scale) {
    if (area == nullptr || !area->hovered()) {
      return;
    }
    area->setTooltipAnchorInsets(scaledIconTooltipAnchor(area, cfg.position, kCellPad, iconSize, scale));
    TooltipManager::instance().syncAnchor(area);
  }

  float computeHoverMultiplier(
      float pointerMain, float itemCenterMain, float itemPitch, float maxMultiplier, float falloffInfluence
  ) {
    if (maxMultiplier <= 1.0F) {
      return 1.0F;
    }
    const float distance = std::abs(pointerMain - itemCenterMain);
    const float influence = itemPitch * falloffInfluence;
    if (distance >= influence) {
      return 1.0F;
    }
    const float t = distance / influence;
    const float cosine = std::cos(t * std::numbers::pi_v<float> * 0.5F);
    // Squared cosine keeps the center pop but drops neighbors toward rest scale faster.
    const float falloff = cosine * cosine;
    return 1.0F + (maxMultiplier - 1.0F) * falloff;
  }

  std::string_view dockEdgeKey(DockEdge edge) {
    switch (edge) {
    case DockEdge::Top:
      return "top";
    case DockEdge::Bottom:
      return "bottom";
    case DockEdge::Left:
      return "left";
    case DockEdge::Right:
      return "right";
    }
    return "bottom";
  }

  void configureDockTooltip(InputArea& area, const DockConfig& cfg, std::string text) {
    area.setTooltip(std::move(text));
    area.setTooltipPlacement(tooltipPlacementAwayFromEdge(dockEdgeKey(cfg.position)));
    area.setTooltipAnchorInsets(
        TooltipAnchorInsets{
            .top = kCellPad,
            .right = kCellPad,
            .bottom = kCellPad,
            .left = kCellPad,
        }
    );
  }

  std::string dockItemTooltipText(const shell::dock::DockItemModel& model) {
    const auto& entry = model.entry;
    std::string text = !entry.name.empty() ? entry.name : !entry.genericName.empty() ? entry.genericName : entry.id;
    if (model.minimizedCount != 0) {
      text += '\n';
      text += model.instanceCount == 1 ? i18n::tr("common.minimized")
                                       : i18n::tr("common.minimized-count", "count", model.minimizedCount);
    }
    return text;
  }

  void applyAnimatedIconScale(
      shell::dock::DockInstance& instance, Node* iconNode, float& visualScale, AnimationManager::Id& animId,
      float targetScale
  ) {
    if (iconNode == nullptr) {
      return;
    }
    if (visualScale < 0.0F) {
      visualScale = targetScale;
      iconNode->setScale(targetScale);
      return;
    }
    if (std::abs(visualScale - targetScale) <= 0.001F) {
      return;
    }
    if (animId != 0) {
      instance.animations.cancel(animId);
    }
    animId = instance.animations.animate(
        visualScale, targetScale, Style::animNormal, Easing::EaseOutCubic,
        [node = iconNode, visualScalePtr = &visualScale](float value) {
          *visualScalePtr = value;
          node->setScale(value);
        },
        [animIdPtr = &animId] { *animIdPtr = 0; }
    );
  }

  bool applyHoverIconScale(
      Node* iconNode, float& visualScale, AnimationManager::Id& animId, shell::dock::DockInstance& instance,
      float targetScale, float restScale, float lerpFactor, DockEdge edge, float baseX, float baseY, float iconSize,
      Box* badge, float badgeSize
  ) {
    if (iconNode == nullptr) {
      return false;
    }
    if (animId != 0) {
      instance.animations.cancel(animId);
      animId = 0;
    }
    if (visualScale < 0.0F) {
      visualScale = restScale;
      applyHoverItemVisual(iconNode, badge, edge, baseX, baseY, iconSize, badgeSize, restScale);
    }
    if (std::abs(visualScale - targetScale) <= 0.002F) {
      if (std::abs(visualScale - targetScale) > 0.0F) {
        visualScale = targetScale;
        applyHoverItemVisual(iconNode, badge, edge, baseX, baseY, iconSize, badgeSize, targetScale);
      }
      return false;
    }
    const float next = visualScale + (targetScale - visualScale) * lerpFactor;
    visualScale = next;
    applyHoverItemVisual(iconNode, badge, edge, baseX, baseY, iconSize, badgeSize, next);
    return true;
  }

} // namespace

namespace shell::dock {

  struct DockItemClickContext {
    DockItemCallbacks callbacks;
  };

  std::string_view dockLauncherIconGlyph(const DockConfig& cfg) {
    return cfg.launcherIcon.empty() ? "grid-dots" : std::string_view{cfg.launcherIcon};
  }

  std::unique_ptr<Flex> makeDockItemRow(const DockConfig& cfg, bool vertical) {
    const auto mainPad = static_cast<float>(cfg.mainAxisPadding);
    const auto crossPad = static_cast<float>(cfg.crossAxisPadding);
    auto row = ui::flex(
        vertical ? FlexDirection::Vertical : FlexDirection::Horizontal,
        {
            .align = FlexAlign::Center,
            .gap = static_cast<float>(cfg.itemSpacing),
            .paddingV = vertical ? mainPad : crossPad,
            .paddingH = vertical ? crossPad : mainPad,
        }
    );
    row->setMirrorInRtl(false);
    return row;
  }

  void handleItemClick(DockInstance& instance, const DockItemAction& action, DockItemClickContext& context);

  std::unique_ptr<InputArea> createLauncherButton(
      DockInstance& instance, const DockConfig& cfg, Renderer& renderer,
      const std::shared_ptr<DockItemClickContext>& clickContext
  ) {
    const DockEdge edge = cfg.position;
    const bool vert = shell::dock::isVerticalEdge(edge);
    const auto iSize = static_cast<float>(cfg.iconSize);
    const float cellMain = iSize + 2.0F * kCellPad;
    const float cellCross = iSize + 2.0F * kCellPad;
    const ImageSourceOptions iconOptions = dockIconSourceOptions(cfg);

    auto areaNode = ui::inputArea({});
    if (!vert) {
      areaNode->setSize(cellMain, cellCross);
    } else {
      areaNode->setSize(cellCross, cellMain);
    }

    auto moldura = ui::node({.x = kCellPad, .y = kCellPad, .width = iSize, .height = iSize});
    moldura->addChild(teclaDoDock(iSize));
    if (!cfg.launcherCustomImage.empty()) {
      auto launcherImage = ui::image({
          .fit = ImageFit::Contain,
          .width = iSize,
          .height = iSize,
          .configure = [&cfg, iSize, &renderer, &iconOptions](Image& image) {
            image.setSourceFile(renderer, cfg.launcherCustomImage, iconOptions);
            image.setForegroundTint(
                cfg.launcherCustomImageColorize ? std::optional<ColorSpec>{colorSpecFromRole(ColorRole::OnSurface)}
                                                : std::nullopt
            );
            image.setPosition(0.0F, 0.0F);
          },
      });
      moldura->addChild(std::move(launcherImage));
    } else {
      auto launcherGlyph = ui::glyph({
          .glyphSize = iSize * kLauncherGlyphSizeRatio,
          .color = colorSpecFromRole(ColorRole::OnSurface),
          .width = iSize * kLauncherGlyphSizeRatio,
          .height = iSize * kLauncherGlyphSizeRatio,
          .configure = [&cfg, iSize](Glyph& glyph) {
            if (!glyph.setGlyph(dockLauncherIconGlyph(cfg))) {
              glyph.setGlyph("grid-dots");
            }
            const float folga = std::round(iSize * (1.0F - kLauncherGlyphSizeRatio) * 0.5F);
            glyph.setPosition(folga, folga);
          },
      });
      moldura->addChild(std::move(launcherGlyph));
    }
    instance.launcherIconNode = areaNode->addChild(std::move(moldura));
    instance.launcherArea = areaNode.get();
    instance.launcherVisualScale = cfg.inactiveScale;
    instance.launcherIconNode->setScale(cfg.inactiveScale);
    if (instance.launcherScaleAnimId != 0) {
      instance.animations.cancel(instance.launcherScaleAnimId);
      instance.launcherScaleAnimId = 0;
    }

    auto* instPtr = &instance;
    configureDockTooltip(*areaNode, cfg, i18n::tr("dock.launcher"));
    areaNode->setAcceptedButtons(InputArea::buttonMask({BTN_LEFT}));
    areaNode->setOnClick([instPtr, clickContext](const InputArea::PointerData& d) {
      if (d.button == BTN_LEFT && clickContext->callbacks.toggleLauncher) {
        clickContext->callbacks.toggleLauncher(*instPtr);
      }
    });

    return areaNode;
  }

  void rebuildItems(
      DockInstance& instance, DockItemSceneDependencies deps, const DockSnapshot& snapshot,
      const DockItemCallbacks& callbacks
  ) {
    uiAssertNotRendering("shell::dock::rebuildItems");
    if (instance.row == nullptr) {
      return;
    }

    if (instance.surface == nullptr) {
      return;
    }
    Renderer& renderer = instance.surface->renderTarget().renderer();

    resetDockItemDragState(instance);

    const auto& cfg = instance.config;
    const DockEdge edge = cfg.position;
    const DockLauncherPosition launcherPosition = cfg.launcherPosition;
    const bool vert = shell::dock::isVerticalEdge(edge);
    const auto iSize = static_cast<float>(cfg.iconSize);
    const int iconDecodeTarget = dockIconDecodeTargetSize(cfg);
    instance.iconRenderScale = renderer.renderScale();
    auto clickContext = std::make_shared<DockItemClickContext>(DockItemClickContext{
        .callbacks = callbacks,
    });

    for (auto& item : instance.items) {
      if (item.scaleAnimId != 0) {
        instance.animations.cancel(item.scaleAnimId);
        item.scaleAnimId = 0;
      }
      if (item.opacityAnimId != 0) {
        instance.animations.cancel(item.opacityAnimId);
        item.opacityAnimId = 0;
      }
    }

    // Clear previous items by recreating the row.
    if (instance.row != nullptr && instance.row->parent() != nullptr) {
      instance.row->parent()->removeChild(instance.row);
      instance.row = nullptr;
    }
    instance.items.clear();
    instance.launcherArea = nullptr;
    instance.launcherIconNode = nullptr;
    instance.launcherVisualScale = -1.0F;
    if (instance.launcherScaleAnimId != 0) {
      instance.animations.cancel(instance.launcherScaleAnimId);
      instance.launcherScaleAnimId = 0;
    }

    auto freshRow = makeDockItemRow(cfg, vert);
    Node* rowParent = instance.viewport != nullptr ? static_cast<Node*>(instance.viewport)
        : instance.slideRoot != nullptr            ? instance.slideRoot
                                                   : static_cast<Node*>(instance.panel);
    instance.row = static_cast<Flex*>(rowParent->addChild(std::move(freshRow)));
    const auto& itemModels = snapshot.items;

    if (launcherPosition == DockLauncherPosition::Start) {
      instance.row->addChild(createLauncherButton(instance, cfg, renderer, clickContext));
    }

    // Reserve up-front so emplace_back never reallocates while lambdas hold raw pointers.
    instance.items.reserve(itemModels.size());
    const std::size_t pinnedCount = cfg.pinned.size();

    for (std::size_t itemIndex = 0; itemIndex < itemModels.size(); ++itemIndex) {
      const auto& model = itemModels[itemIndex];
      auto& item = instance.items.emplace_back();
      DockItemAction action{
          .entry = model.entry,
          .idLower = model.idLower,
          .startupWmClassLower = model.startupWmClassLower,
          .windowLookupIdLower = model.windowLookupIdLower,
          .windowLookupWmClassLower = model.windowLookupWmClassLower,
      };

      const float cellMain = iSize + 2.0F * kCellPad;
      const float cellCross = iSize + 2.0F * kCellPad;
      auto areaNode = ui::inputArea({});
      if (!vert) {
        areaNode->setSize(cellMain, cellCross);
      } else {
        areaNode->setSize(cellCross, cellMain);
      }

      std::string iconPath;
      std::optional<LoadedImageFile> source;
      if (!model.customIconName.empty()) {
        iconPath = deps.iconResolver.resolve(model.customIconName, iconDecodeTarget);
      }
      if (iconPath.empty() && model.customIconPixels != nullptr && !model.customIconPixels->rgba.empty()) {
        source = LoadedImageFile{
            .rgba = model.customIconPixels->rgba,
            .width = model.customIconPixels->width,
            .height = model.customIconPixels->height,
        };
      }
      if (iconPath.empty() && !source.has_value() && !model.entry.icon.empty()) {
        iconPath = deps.iconResolver.resolve(model.entry.icon, iconDecodeTarget);
      }
      if (iconPath.empty() && !source.has_value()) {
        if (const auto internal = internal_apps::metadataForDesktopEntry(model.entry); internal.has_value()) {
          iconPath = internal->iconPath;
        }
      }
      if (iconPath.empty() && !source.has_value()) {
        iconPath = deps.iconResolver.resolve("application-x-executable", iconDecodeTarget);
      }
      const int density = static_cast<int>(
          std::ceil(static_cast<float>(iconDecodeTarget) * std::max(1.0F, renderer.renderScale()) / iSize)
      );
      if (cfg.iconShadow && !source.has_value() && !iconPath.empty()) {
        const int target =
            static_cast<int>(std::round(static_cast<float>(iconDecodeTarget) * std::max(1.0F, renderer.renderScale())));
        if (auto loaded = loadImageFile(iconPath, target); loaded) {
          source = std::move(*loaded);
        }
      }
      const float iIcone = iconeNosso(iconPath) ? iSize : std::round(iSize * kIconeSolto);
      auto iconImg = ui::image({
          .width = iIcone,
          .height = iIcone,
          .configure = [&renderer, &source, iconPath, iconOptions = dockIconSourceOptions(cfg),
                        &shell = deps.model.config.config().shell, &cfg](Image& image) {
            image.setAppIconColorization(effectiveShellAppIconColorizationTint(shell, cfg.colorizeIcons));
            if (source) {
              image.setSourceRaw(
                  renderer, source->rgba.data(), source->rgba.size(), source->width, source->height, 0,
                  PixmapFormat::RGBA, true
              );
            } else if (!iconPath.empty()) {
              image.setSourceFile(renderer, iconPath, iconOptions);
            }
            image.setPosition(0.0F, 0.0F);
          },
      });

      const auto makeFallbackGlyph = [iIcone] {
        return ui::glyph({
            .glyph = "app-window",
            .glyphSize = iIcone,
            .color = colorSpecFromRole(ColorRole::OnSurface),
            .width = iIcone,
            .height = iIcone,
            .configure = [](Glyph& glyph) { glyph.setPosition(0.0F, 0.0F); },
        });
      };

      if (iconImg->hasImage()) {
        item.iconImage = iconImg.get();
        if (cfg.iconShadow && source) {
          const auto mask = makeIconShadow(*source, static_cast<int>(iIcone), density);
          const auto shadowStyle = surface_shadow::maskStyle(deps.model.config.config().shell.shadow);
          constexpr auto padding = surface_shadow::kMaskPadding;
          auto group = ui::node({.width = iIcone, .height = iIcone});
          group->addChild(
              ui::image({
                  .width = iIcone + 2 * padding,
                  .height = iIcone + 2 * padding,
                  .configure = [&](Image& image) {
                    image.setSourceRaw(
                        renderer, mask.rgba.data(), mask.rgba.size(), mask.width, mask.height, 0, PixmapFormat::RGBA,
                        true
                    );
                    image.setForegroundTint(ColorSpec{.fixed = shadowStyle.tint});
                    image.setPosition(
                        static_cast<float>(shadowStyle.offset.x - padding),
                        static_cast<float>(shadowStyle.offset.y - padding)
                    );
                  },
              })
          );
          iconImg->setPosition(0, 0);
          group->addChild(std::move(iconImg));
          item.iconNode = areaNode->addChild(std::move(group));
        } else {
          item.iconNode = areaNode->addChild(std::move(iconImg));
        }
      } else if (iconImg->loadState() == ImageLoadState::Loading) {
        // The icon and its fallback glyph share one group so hover scale and opacity apply to whichever is shown.
        item.iconImage = iconImg.get();
        auto group = ui::node({.width = iIcone, .height = iIcone});
        auto fallback = makeFallbackGlyph();
        fallback->setPosition(0, 0);
        fallback->setVisible(false);
        Node* fallbackPtr = fallback.get();
        iconImg->setPosition(0, 0);
        iconImg->setAsyncReadyCallback([image = iconImg.get(), fallbackPtr] {
          if (image->loadState() == ImageLoadState::Failed) {
            image->setVisible(false);
            fallbackPtr->setVisible(true);
          }
        });
        group->addChild(std::move(iconImg));
        group->addChild(std::move(fallback));
        item.iconNode = areaNode->addChild(std::move(group));
      } else {
        item.iconNode = areaNode->addChild(makeFallbackGlyph());
      }

      // Cada ícone numa tecla em relevo. Tecla, ícone e sombra de dentro viram um nó só, para a ampliação do mouse levar
      // os três juntos. O ícone já nasce no tamanho de dentro: encolhido aqui, o que ainda carregava saía a 100% (24/12).
      if (item.iconNode != nullptr) {
        auto solto = areaNode->removeChild(item.iconNode);
        if (solto) {
          const float folga = std::round((iSize - iIcone) * 0.5F);
          solto->setPosition(folga, folga);
          auto moldura = ui::node({.x = kCellPad, .y = kCellPad, .width = iSize, .height = iSize});
          item.tecla = static_cast<Box*>(moldura->addChild(teclaDoDock(iSize)));
          moldura->addChild(std::move(solto));
          item.afundada = static_cast<Box*>(moldura->addChild(ui::box({
              .fill = norvald::estilo::transparente(),
              .border = norvald::estilo::porModo(rgba(0.0F, 0.0F, 0.0F, 0.5F), norvald::estilo::rgb(0x705632, 0.36F)),
              .borderWidth = 1.0F,
              .radius = std::round(iSize * kRaioTecla),
              .width = iSize,
              .height = iSize,
              .visible = false,
              .configure = [](Box& box) { box.setBackgroundFinish(norvald::relevo::fundo(1.1F)); },
          })));
          item.iconNode = areaNode->addChild(std::move(moldura));
        }
      }

      // v4: luz de lareira (.45) sob o ícone, só sem a ampliação: com ela, eram dois movimentos ao mesmo tempo.
      if (!cfg.magnification) {
        float lx = 0.0F;
        float ly = 0.0F;
        float lw = 0.0F;
        float lh = 0.0F;
        posicaoDaLuz(edge, iSize, cellMain, lx, ly, lw, lh);
        item.luz = static_cast<Box*>(areaNode->addChild(ui::box({
            .fill = norvald::estilo::porModo(norvald::estilo::rgb(0xe0a15e, 0.45F), norvald::estilo::rgb(0x8a5a12, 0.40F)), // lareira .45
            .radius = std::min(lw, lh) * 0.5F,
            .softness = 6.0F,
            .width = lw,
            .height = lh,
            .opacity = 0.0F,
            .configure = [lx, ly](Box& box) { box.setPosition(lx, ly); },
        })));
      }

      if (cfg.showDots) {
        item.dotIndicators[0] = static_cast<Box*>(areaNode->addChild(ui::box({
            .fill = norvald::estilo::cobre(),
            .radius = kLampada * 0.5F,
            .width = kLampada,
            .height = kLampada,
            .visible = false,
            .configure = [](Box& box) {
              box.setBackgroundFinish([](RoundedRectStyle& s) {
                s.relief.glow = norvald::estilo::corDestaque(0.55F);
                s.relief.glowBlur = 5.0F;
              });
            },
        })));
      }

      areaNode->addChild(
          ui::box({
              .out = &item.minimizedIndicator,
              .fill = colorSpecFromRole(ColorRole::Secondary),
              .radius = kMinimizedIndicatorThickness * 0.5F,
              .width = vert ? kMinimizedIndicatorThickness : kMinimizedIndicatorLength,
              .height = vert ? kMinimizedIndicatorLength : kMinimizedIndicatorThickness,
              .visible = false,
              .participatesInLayout = false,
              .configure = [vert, edge, cellMain](Box& box) {
                const float centered = std::round((cellMain - kMinimizedIndicatorLength) * 0.5F);
                const bool atStart = edge == DockEdge::Top || edge == DockEdge::Left;
                const float outer = atStart ? 1.0F : std::round(cellMain - kMinimizedIndicatorThickness - 1.0F);
                box.setPosition(vert ? outer : centered, vert ? centered : outer);
              },
          })
      );

      if (cfg.showInstanceCount) {
        const float bd = std::max(kBadgeMinSize, iSize * kBadgeSizeRatio);

        areaNode->addChild(
            ui::box({
                .out = &item.badge,
                .radius = bd * 0.5F,
                .width = bd,
                .height = bd,
                .visible = false,
                .configure = [edge, iSize, bd](Box& box) {
                  applyBadgeVisual(&box, edge, kCellPad, kCellPad, iSize, bd, 1.0F);
                },
            })
        );

        item.badge->addChild(
            ui::label({
                .out = &item.badgeLabel,
                .fontSize = bd * kBadgeFontRatio,
                .fontWeight = FontWeight::Bold,
                .maxLines = 1,
                .visible = false,
            })
        );
      }

      auto* instPtr = &instance;

      item.tooltipText = dockItemTooltipText(model);
      configureDockTooltip(*areaNode, cfg, item.tooltipText);
      areaNode->setAcceptedButtons(InputArea::buttonMask({BTN_LEFT, BTN_RIGHT}));
      const bool itemPinned = itemIndex < pinnedCount;
      areaNode->setOnEnter([instPtr, clickContext, itemIndex, action](const InputArea::PointerData&) {
        if (itemIndex >= instPtr->items.size() || instPtr->drag.active) {
          return;
        }
        animarElevacao(*instPtr, instPtr->items[itemIndex], true);
        if (clickContext->callbacks.hoverEnter) {
          clickContext->callbacks.hoverEnter(*instPtr, action, itemIndex);
        }
      });
      areaNode->setOnLeave([instPtr, clickContext, itemIndex] {
        if (itemIndex < instPtr->items.size()) {
          animarElevacao(*instPtr, instPtr->items[itemIndex], false);
        }
        if (clickContext->callbacks.hoverLeave) {
          clickContext->callbacks.hoverLeave(*instPtr);
        }
      });
      areaNode->setOnPress([instPtr, clickContext, itemIndex, itemPinned](const InputArea::PointerData& d) {
        if (itemIndex < instPtr->items.size()) {
          auto& apertado = instPtr->items[itemIndex];
          afundar(apertado, apertado.emUso || (d.pressed && d.button == BTN_LEFT));
        }
        if (d.pressed && clickContext->callbacks.hoverPress) {
          clickContext->callbacks.hoverPress(*instPtr); // qualquer clique no dock fecha a espiada
        }
        if (d.button != BTN_LEFT) {
          return;
        }
        auto& drag = instPtr->drag;
        const auto& dockCfg = instPtr->config;
        if (d.pressed) {
          if (!itemPinned) {
            return;
          }
          resetDockItemDragState(*instPtr);
          drag.pinned = true;
          drag.sourceIndex = itemIndex;
          drag.startMain = pointerMainOnRow(dockCfg, instPtr->items[itemIndex].area, d.localX, d.localY);
          drag.currentMain = drag.startMain;
          drag.targetIndex = itemIndex;
          drag.holdTimer.start(kDragHoldDelay, [instPtr, itemIndex] {
            if (instPtr->drag.sourceIndex == itemIndex && !instPtr->drag.active) {
              instPtr->drag.armed = true;
              dismissDockTooltipImpl();
            }
          });
          return;
        }

        if (drag.sourceIndex != itemIndex) {
          return;
        }

        if (drag.active) {
          if (clickContext->callbacks.endDrag) {
            clickContext->callbacks.endDrag(*instPtr, true);
          }
          return;
        }

        drag.holdTimer.stop();
        if (drag.armed) {
          if (clickContext->callbacks.endDrag) {
            clickContext->callbacks.endDrag(*instPtr, false);
          }
        } else {
          resetDockItemDragState(*instPtr);
        }
      });
      areaNode->setOnMotion([instPtr, clickContext, itemIndex, itemPinned](const InputArea::PointerData& d) {
        if (clickContext->callbacks.hoverMotion) {
          clickContext->callbacks.hoverMotion(*instPtr);
        }
        if (!itemPinned || instPtr->drag.sourceIndex != itemIndex) {
          return;
        }
        if (!instPtr->drag.armed && !instPtr->drag.active) {
          return;
        }

        const auto& dockCfg = instPtr->config;
        const float mainPos = pointerMainOnRow(dockCfg, instPtr->items[itemIndex].area, d.localX, d.localY);
        instPtr->drag.currentMain = mainPos;
        if (instPtr->drag.active) {
          if (clickContext->callbacks.updateDrag) {
            clickContext->callbacks.updateDrag(*instPtr, mainPos);
          }
        } else if (instPtr->drag.armed && clickContext->callbacks.beginDrag) {
          clickContext->callbacks.beginDrag(*instPtr, itemIndex, mainPos);
        }
      });
      areaNode->setOnClick([action = std::move(action), instPtr, clickContext](const InputArea::PointerData& d) {
        if (d.button == BTN_RIGHT) {
          if (clickContext->callbacks.openItemMenu) {
            clickContext->callbacks.openItemMenu(*instPtr, action);
          }
          return;
        }
        if (d.button != BTN_LEFT) {
          return;
        }
        if (instPtr->suppressItemClick) {
          instPtr->suppressItemClick = false;
          return;
        }
        if (instPtr->drag.active || instPtr->drag.armed) {
          return;
        }
        handleItemClick(*instPtr, action, *clickContext);
      });

      item.area = static_cast<InputArea*>(instance.row->addChild(std::move(areaNode)));
      const float iconScale = model.active ? cfg.activeScale : cfg.inactiveScale;
      if (cfg.magnification) {
        Node* iconNode = item.iconNode;
        if (iconNode != nullptr) {
          item.visualScale = iconScale;
          item.hoverMainOffset = 0.0F;
          const float badgeSize = std::max(kBadgeMinSize, iSize * kBadgeSizeRatio);
          applyHoverItemVisual(iconNode, item.badge, edge, kCellPad, kCellPad, iSize, badgeSize, iconScale);
        }
      }
    }

    if (launcherPosition == DockLauncherPosition::End) {
      instance.row->addChild(createLauncherButton(instance, cfg, renderer, clickContext));
    }

    if (cfg.magnification && instance.launcherIconNode != nullptr) {
      const float launcherScale = cfg.inactiveScale;
      instance.launcherVisualScale = launcherScale;
      applyHoverItemVisual(
          instance.launcherIconNode, nullptr, edge, kCellPad, launcherIconBaseY(cfg, iSize), iSize, 0.0F, launcherScale
      );
    }

    shell::dock::resizeSurface(instance, cfg, deps.model.config.config().shell.shadow);

    if (cfg.magnification && instance.surface != nullptr) {
      instance.surface->requestFrameTick();
      instance.surface->requestRedraw();
    }
  }

  void updateVisuals(DockInstance& instance, DockItemSceneDependencies deps, const DockSnapshot& snapshot) {
    if (instance.surface == nullptr) {
      return;
    }
    Renderer& renderer = instance.surface->renderTarget().renderer();

    const auto& cfg = instance.config;
    const auto& shell = deps.model.config.config().shell;
    const DockEdge edge = cfg.position;
    const std::size_t itemCount = std::min(instance.items.size(), snapshot.items.size());

    for (std::size_t itemIndex = 0; itemIndex < itemCount; ++itemIndex) {
      auto& item = instance.items[itemIndex];
      const auto& model = snapshot.items[itemIndex];
      const bool dragActive = instance.drag.active;
      const bool isDraggedItem = dragActive && itemIndex == instance.drag.sourceIndex;
      const float iconScale = model.active ? cfg.activeScale : cfg.inactiveScale;
      const float iconOpacity = model.active ? cfg.activeOpacity : cfg.inactiveOpacity;
      applyShellAppIconColorization(item.iconImage, shell, cfg);
      Node* iconNode = item.iconNode;

      if (iconNode != nullptr) {
        if (!cfg.magnification) {
          if (!isDraggedItem) {
            iconNode->setPosition(kCellPad, kCellPad);
          }
          if (item.visualScale < 0.0F) {
            item.visualScale = iconScale;
            iconNode->setScale(iconScale);
          } else if (!isDraggedItem && std::abs(item.visualScale - iconScale) > 0.001F) {
            applyAnimatedIconScale(instance, iconNode, item.visualScale, item.scaleAnimId, iconScale);
          }
        }

        if (item.badge != nullptr && !cfg.magnification) {
          const float bd = std::max(kBadgeMinSize, static_cast<float>(cfg.iconSize) * kBadgeSizeRatio);
          applyBadgeVisual(item.badge, edge, kCellPad, kCellPad, static_cast<float>(cfg.iconSize), bd, 1.0F);
        }

        if (!cfg.magnification && !dragActive) {
          item.hoverMainOffset = 0.0F;
          applyItemMainOffset(item.area, shell::dock::isVerticalEdge(edge), item.restMainPos, item.restCrossPos, 0.0F);
          if (item.area != nullptr) {
            item.area->setZIndex(0);
          }
        }

        if (!isDraggedItem) {
          if (item.visualOpacity < 0.0F) {
            item.visualOpacity = iconOpacity;
            iconNode->setOpacity(iconOpacity);
          } else if (std::abs(item.visualOpacity - iconOpacity) > 0.001F) {
            if (item.opacityAnimId != 0) {
              instance.animations.cancel(item.opacityAnimId);
            }
            item.opacityAnimId = instance.animations.animate(
                item.visualOpacity, iconOpacity, Style::animNormal, Easing::EaseOutCubic,
                [node = iconNode, itemPtr = &item](float value) {
                  itemPtr->visualOpacity = value;
                  node->setOpacity(value);
                },
                [itemPtr = &item] { itemPtr->opacityAnimId = 0; }
            );
          }
        }
      }

      const std::size_t count = model.instanceCount;
      if (item.area != nullptr) {
        const std::string tooltipText = dockItemTooltipText(model);
        if (item.tooltipText != tooltipText) {
          item.tooltipText = tooltipText;
          item.area->setTooltip(item.tooltipText);
        }
      }
      if (item.minimizedIndicator != nullptr) {
        item.minimizedIndicator->setVisible(model.allMinimized);
      }

      item.emUso = model.active;
      afundar(item, model.active);

      // aberto acende a lâmpada; em uso ela vira um traço
      if (cfg.showDots && item.dotIndicators[0] != nullptr) {
        Box* lampada = item.dotIndicators[0];
        lampada->setVisible(count > 0 && !model.allMinimized);
        const float cellMain = static_cast<float>(cfg.iconSize) + 2.0F * kCellPad;
        const float comprimento = model.active ? kLampadaEmUso : kLampada;
        const float meio = std::round((cellMain - comprimento) * 0.5F);
        const float beira = edge == DockEdge::Bottom || edge == DockEdge::Right ? cellMain - kLampada - 1.0F : 1.0F;
        if (shell::dock::isVerticalEdge(edge)) {
          lampada->setSize(kLampada, comprimento);
          lampada->setPosition(beira, meio);
        } else {
          lampada->setSize(comprimento, kLampada);
          lampada->setPosition(meio, beira);
        }
      }

      if (item.badge != nullptr && item.badgeLabel != nullptr) {
        const bool show = count >= 2;
        item.badge->setVisible(show);
        item.badgeLabel->setVisible(show);
        if (show) {
          const std::string label = (count > 9) ? "9+" : std::to_string(count);
          item.badgeLabel->setText(label);
          item.badgeLabel->setColor(colorSpecFromRole(ColorRole::OnPrimary));
          item.badge->setFill(colorSpecFromRole(ColorRole::Primary));
          const float bd = std::max(kBadgeMinSize, static_cast<float>(cfg.iconSize) * kBadgeSizeRatio);
          item.badgeLabel->measure(renderer);
          item.badgeLabel->setPosition(
              std::round((bd - item.badgeLabel->width()) * 0.5F), std::round((bd - item.badgeLabel->height()) * 0.5F)
          );
        }
      }
    }

    if (instance.drag.active) {
      applyDragVisuals(instance, cfg);
    }

    if (!cfg.magnification && instance.launcherIconNode != nullptr) {
      const float iconScale = cfg.inactiveScale;
      const auto iSize = static_cast<float>(cfg.iconSize);
      instance.launcherIconNode->setPosition(kCellPad, launcherIconBaseY(cfg, iSize));
      if (instance.launcherVisualScale < 0.0F) {
        instance.launcherVisualScale = iconScale;
        instance.launcherIconNode->setScale(iconScale);
      } else if (std::abs(instance.launcherVisualScale - iconScale) > 0.001F) {
        applyAnimatedIconScale(
            instance, instance.launcherIconNode, instance.launcherVisualScale, instance.launcherScaleAnimId, iconScale
        );
      }
      instance.launcherHoverMainOffset = 0.0F;
      applyItemMainOffset(
          instance.launcherArea, shell::dock::isVerticalEdge(edge), instance.launcherRestMainPos,
          instance.launcherRestCrossPos, 0.0F
      );
      if (instance.launcherArea != nullptr) {
        instance.launcherArea->setZIndex(0);
      }
    }

    // Magnification owns active/inactive scale via updateHoverZoom; kick it on focus updates.
    if (cfg.magnification
        && instance.surface != nullptr
        && updateHoverZoom(instance, snapshot, kHoverZoomReferenceFrameMs)) {
      instance.surface->requestFrameTick();
      instance.surface->requestRedraw();
    }
  }

  void clearHoverZoom(DockInstance& instance, const DockSnapshot& snapshot) {
    instance.hoverPointerValid = false;
    if (instance.surface == nullptr) {
      return;
    }
    updateHoverZoom(instance, snapshot, kHoverZoomReferenceFrameMs);
    instance.surface->requestFrameTick();
    instance.surface->requestRedraw();
  }

  bool syncHoverPointerFromScene(DockInstance& instance, const DockConfig& cfg, float sceneX, float sceneY) {
    if (instance.row == nullptr) {
      instance.hoverPointerValid = false;
      return false;
    }

    float localX = 0.0F;
    float localY = 0.0F;
    if (!Node::mapFromScene(instance.row, sceneX, sceneY, localX, localY)) {
      instance.hoverPointerValid = false;
      return false;
    }

    const bool vertical = shell::dock::isVerticalEdge(cfg.position);
    const float cellMain = static_cast<float>(cfg.iconSize) + 2.0F * kCellPad;
    const float itemPitch = cellMain + static_cast<float>(cfg.itemSpacing);
    const float mainPad = itemPitch * kHoverZoomInfluence;
    const float crossPad = static_cast<float>(shell::dock::dockHoverZoomCrossPad(cfg)) + kCellPad;
    const float main = vertical ? localY : localX;
    const float cross = vertical ? localX : localY;
    const float mainSize = vertical ? instance.row->height() : instance.row->width();
    const float crossSize = vertical ? instance.row->width() : instance.row->height();
    if (main < -mainPad || main > mainSize + mainPad || cross < -crossPad || cross > crossSize + crossPad) {
      instance.hoverPointerValid = false;
      return false;
    }

    instance.hoverPointerMain = main;
    instance.hoverPointerValid = true;
    return true;
  }

  bool updateHoverZoom(DockInstance& instance, const DockSnapshot& snapshot, float deltaMs) {
    const auto& cfg = instance.config;
    if (!cfg.magnification || instance.row == nullptr) {
      return false;
    }
    if (instance.drag.active) {
      applyDragVisuals(instance, cfg);
      return false;
    }

    const float lerpFactor = hoverZoomFrameLerp(deltaMs);
    const DockEdge edge = cfg.position;
    const bool vertical = shell::dock::isVerticalEdge(edge);
    const auto iSize = static_cast<float>(cfg.iconSize);
    const float cellMain = iSize + 2.0F * kCellPad;
    const float itemPitch = cellMain + static_cast<float>(cfg.itemSpacing);
    const float badgeSize = std::max(kBadgeMinSize, iSize * kBadgeSizeRatio);
    const float baseLauncherScale = cfg.inactiveScale;
    const bool pointerActive = instance.pointerInside && instance.hoverPointerValid;
    const std::size_t itemCount = std::min(instance.items.size(), snapshot.items.size());
    bool needsMoreFrames = false;

    struct HoverSlot {
      InputArea* area = nullptr;
      Box* badge = nullptr;
      Node* iconNode = nullptr;
      float* visualScale = nullptr;
      float* hoverMainOffset = nullptr;
      AnimationManager::Id* scaleAnimId = nullptr;
      float restMainPos = 0.0F;
      float restCrossPos = 0.0F;
      float baseScale = 1.0F;
      float targetScale = 1.0F;
      float targetMainOffset = 0.0F;
      float restCenterMain = 0.0F;
      float iconBaseX = kCellPad;
      float iconBaseY = kCellPad;
    };

    std::vector<HoverSlot> slots;
    slots.reserve(itemCount + 1U);
    if (cfg.launcherPosition == DockLauncherPosition::Start && instance.launcherArea != nullptr) {
      slots.push_back(
          HoverSlot{
              .area = instance.launcherArea,
              .iconNode = instance.launcherIconNode,
              .visualScale = &instance.launcherVisualScale,
              .hoverMainOffset = &instance.launcherHoverMainOffset,
              .scaleAnimId = &instance.launcherScaleAnimId,
              .restMainPos = instance.launcherRestMainPos,
              .restCrossPos = instance.launcherRestCrossPos,
              .baseScale = baseLauncherScale,
              .restCenterMain = itemRestCenterMain(instance.launcherRestMainPos, cellMain),
              .iconBaseX = kCellPad,
              .iconBaseY = launcherIconBaseY(cfg, iSize),
          }
      );
    }
    for (std::size_t itemIndex = 0; itemIndex < itemCount; ++itemIndex) {
      auto& item = instance.items[itemIndex];
      const auto& model = snapshot.items[itemIndex];
      Node* iconNode = item.iconNode;
      slots.push_back(
          HoverSlot{
              .area = item.area,
              .badge = item.badge,
              .iconNode = iconNode,
              .visualScale = &item.visualScale,
              .hoverMainOffset = &item.hoverMainOffset,
              .scaleAnimId = &item.scaleAnimId,
              .restMainPos = item.restMainPos,
              .restCrossPos = item.restCrossPos,
              .baseScale = model.active ? cfg.activeScale : cfg.inactiveScale,
              .restCenterMain = itemRestCenterMain(item.restMainPos, cellMain),
          }
      );
    }
    if (cfg.launcherPosition == DockLauncherPosition::End && instance.launcherArea != nullptr) {
      slots.push_back(
          HoverSlot{
              .area = instance.launcherArea,
              .iconNode = instance.launcherIconNode,
              .visualScale = &instance.launcherVisualScale,
              .hoverMainOffset = &instance.launcherHoverMainOffset,
              .scaleAnimId = &instance.launcherScaleAnimId,
              .restMainPos = instance.launcherRestMainPos,
              .restCrossPos = instance.launcherRestCrossPos,
              .baseScale = baseLauncherScale,
              .restCenterMain = itemRestCenterMain(instance.launcherRestMainPos, cellMain),
              .iconBaseX = kCellPad,
              .iconBaseY = launcherIconBaseY(cfg, iSize),
          }
      );
    }

    std::vector<float> slotScales;
    slotScales.reserve(slots.size());
    for (HoverSlot& slot : slots) {
      const float hoverMultiplier = pointerActive ? computeHoverMultiplier(
                                                        instance.hoverPointerMain, slot.restCenterMain, itemPitch,
                                                        cfg.magnificationScale, kHoverZoomFalloffInfluence
                                                    )
                                                  : 1.0F;
      slot.targetScale = slot.baseScale * hoverMultiplier;
      slotScales.push_back(slot.targetScale);
    }

    std::vector<float> targetOffsets;
    if (pointerActive) {
      computeSymmetricSpreadOffsets(slotScales, iSize, targetOffsets);
      std::vector<float> restMainPos;
      restMainPos.reserve(slots.size());
      for (const HoverSlot& slot : slots) {
        restMainPos.push_back(slot.restMainPos);
      }
      const float rowMainSize = vertical ? instance.row->height() : instance.row->width();
      const auto mainPad = static_cast<float>(cfg.mainAxisPadding);
      clampSpreadOffsetsToBounds(
          restMainPos, slotScales, cellMain, iSize, mainPad, rowMainSize - mainPad, targetOffsets
      );
    } else {
      targetOffsets.assign(slots.size(), 0.0F);
    }

    for (std::size_t index = 0; index < slots.size(); ++index) {
      slots[index].targetMainOffset = targetOffsets[index];
    }

    for (HoverSlot& slot : slots) {
      if (lerpHoverMainOffset(*slot.hoverMainOffset, pointerActive ? slot.targetMainOffset : 0.0F, lerpFactor)) {
        needsMoreFrames = true;
      }
      applyItemMainOffset(slot.area, vertical, slot.restMainPos, slot.restCrossPos, *slot.hoverMainOffset);

      if (applyHoverIconScale(
              slot.iconNode, *slot.visualScale, *slot.scaleAnimId, instance, slot.targetScale, slot.baseScale,
              lerpFactor, edge, slot.iconBaseX, slot.iconBaseY, iSize, slot.badge, badgeSize
          )) {
        needsMoreFrames = true;
      }

      const float paintScale = *slot.visualScale > 0.0F ? *slot.visualScale : slot.targetScale;
      applyHoverZoomZIndex(slot.area, paintScale);
      if (!instance.drag.active) {
        syncHoveredTooltipAnchor(slot.area, cfg, iSize, paintScale);
      }
    }

    if (needsMoreFrames && instance.sceneRoot != nullptr) {
      instance.sceneRoot->markPaintDirty();
    }
    return needsMoreFrames;
  }

  void syncDockItemRestPositions(DockInstance& instance, const DockConfig& cfg) {
    if (instance.row == nullptr) {
      return;
    }
    const bool vertical = shell::dock::isVerticalEdge(cfg.position);
    if (cfg.launcherPosition == DockLauncherPosition::Start && instance.launcherArea != nullptr) {
      instance.launcherRestMainPos = vertical ? instance.launcherArea->y() : instance.launcherArea->x();
      instance.launcherRestCrossPos = vertical ? instance.launcherArea->x() : instance.launcherArea->y();
      instance.launcherHoverMainOffset = 0.0F;
    }
    for (auto& item : instance.items) {
      if (item.area == nullptr) {
        continue;
      }
      item.restMainPos = vertical ? item.area->y() : item.area->x();
      item.restCrossPos = vertical ? item.area->x() : item.area->y();
      item.hoverMainOffset = 0.0F;
    }
    if (cfg.launcherPosition == DockLauncherPosition::End && instance.launcherArea != nullptr) {
      instance.launcherRestMainPos = vertical ? instance.launcherArea->y() : instance.launcherArea->x();
      instance.launcherRestCrossPos = vertical ? instance.launcherArea->x() : instance.launcherArea->y();
      instance.launcherHoverMainOffset = 0.0F;
    }
  }

  void pularIcone(DockInstance& instance, const DockItemAction& action) {
    for (std::size_t i = 0; i < std::min(instance.items.size(), instance.snapshot.items.size()); ++i) {
      Node* icone = instance.items[i].iconNode;
      if (icone == nullptr || instance.snapshot.items[i].idLower != action.idLower) {
        continue;
      }
      instance.animations.cancelForOwner(icone);
      instance.animations.animate(
          0.0F, 1.0F, kPuloMs, Easing::Linear,
          [icone, edge = instance.config.position](float t) {
            // um pulo alto e um curto, como quem cai de volta no lugar
            constexpr float kPrimeiro = 0.62F;
            const float u = t < kPrimeiro ? t / kPrimeiro : (t - kPrimeiro) / (1.0F - kPrimeiro);
            const float altura = (t < kPrimeiro ? kPuloPx : kPuloPx * 0.3F) * 4.0F * u * (1.0F - u);
            float dx = 0.0F;
            float dy = 0.0F;
            shiftAlongEdge(edge, dx, dy, -altura);
            icone->setTranslate(dx, dy);
          },
          {}, icone
      );
      if (instance.surface != nullptr) {
        instance.surface->requestRedraw();
      }
      return;
    }
  }

  void handleItemClick(DockInstance& instance, const DockItemAction& action, DockItemClickContext& context) {
    if (context.callbacks.activateOrLaunch) {
      context.callbacks.activateOrLaunch(instance, action);
    }
  }

  // ── Drag-to-reorder ──────────────────────────────────────────────────────────

  std::size_t computeDragTargetIndex(const DockInstance& instance, const DockConfig& cfg, float mainPos) {
    const std::size_t pinnedCount = cfg.pinned.size();
    if (pinnedCount == 0 || instance.items.empty()) {
      return 0;
    }
    const float cellMain = static_cast<float>(cfg.iconSize) + 2.0F * kCellPad;
    const float pitch = cellMain + static_cast<float>(cfg.itemSpacing);

    std::size_t target = 0;
    const std::size_t limit = std::min(pinnedCount, instance.items.size());
    for (std::size_t i = 0; i < limit; ++i) {
      const auto& item = instance.items[i];
      if (item.area == nullptr) {
        continue;
      }
      const float restCenter = item.restMainPos + cellMain * 0.5F;
      if (mainPos > restCenter + pitch * 0.05F) {
        target = i + 1;
      }
    }
    return std::min(target, pinnedCount);
  }

  void applyDragVisuals(DockInstance& instance, const DockConfig& cfg) {
    if (!instance.drag.active || instance.items.empty()) {
      return;
    }
    const bool vertical = shell::dock::isVerticalEdge(cfg.position);
    const float cellMain = static_cast<float>(cfg.iconSize) + 2.0F * kCellPad;
    const float pitch = cellMain + static_cast<float>(cfg.itemSpacing);
    const std::size_t pinnedCount = cfg.pinned.size();
    const std::size_t source = instance.drag.sourceIndex;
    const std::size_t target = instance.drag.targetIndex;

    for (std::size_t i = 0; i < instance.items.size(); ++i) {
      auto& item = instance.items[i];
      if (item.area == nullptr) {
        continue;
      }

      float extraOffset = 0.0F;
      if (i == source) {
        extraOffset = instance.drag.currentMain - instance.drag.startMain;
        item.area->setZIndex(200);
        Node* iconNode = item.iconNode;
        if (iconNode != nullptr) {
          iconNode->setOpacity(0.85F);
        }
      } else if (i < pinnedCount) {
        item.area->setZIndex(0);
        const bool before = (i < source && i >= target);
        const bool after = (i > source && i < target);
        if (before) {
          extraOffset = pitch;
        } else if (after) {
          extraOffset = -pitch;
        }
        Node* iconNode = item.iconNode;
        if (iconNode != nullptr) {
          iconNode->setOpacity(item.visualOpacity >= 0.0F ? item.visualOpacity : 1.0F);
        }
      } else {
        item.area->setZIndex(0);
        Node* iconNode = item.iconNode;
        if (iconNode != nullptr) {
          iconNode->setOpacity(item.visualOpacity >= 0.0F ? item.visualOpacity : 1.0F);
        }
      }

      item.dragMainOffset = extraOffset;
      const float totalMain = item.restMainPos + item.hoverMainOffset + extraOffset;
      if (!vertical) {
        item.area->setPosition(totalMain, item.restCrossPos);
      } else {
        item.area->setPosition(item.restCrossPos, totalMain);
      }
    }
  }

  void clearDragVisuals(DockInstance& instance, const DockConfig& cfg) {
    const bool vertical = shell::dock::isVerticalEdge(cfg.position);
    for (auto& item : instance.items) {
      if (item.area == nullptr) {
        continue;
      }
      item.dragMainOffset = 0.0F;
      item.isDragGhost = false;
      item.area->setZIndex(0);
      const float totalMain = item.restMainPos + item.hoverMainOffset;
      if (!vertical) {
        item.area->setPosition(totalMain, item.restCrossPos);
      } else {
        item.area->setPosition(item.restCrossPos, totalMain);
      }
      Node* iconNode = item.iconNode;
      if (iconNode != nullptr) {
        const float opacity = item.visualOpacity >= 0.0F ? item.visualOpacity : 1.0F;
        iconNode->setOpacity(opacity);
      }
    }
  }

  // Diz ao compositor onde fica o ícone de cada app, para minimizar/restaurar irem até ele (ChromeOS).
  // Coordenadas em pixels lógicos da superfície do dock: slideRoot > viewport > row > área do item.
  void syncDockMinimizeRectangles(DockInstance& instance, CompositorPlatform& platform) {
    if (instance.surface == nullptr || instance.slideRoot == nullptr || instance.viewport == nullptr
        || instance.row == nullptr) {
      return;
    }
    wl_surface* wlSurface = instance.surface->wlSurface();
    if (wlSurface == nullptr) {
      return;
    }
    const float baseX = instance.slideRoot->x() + instance.viewport->x() + instance.row->x();
    const float baseY = instance.slideRoot->y() + instance.viewport->y() + instance.row->y();
    const std::size_t count = std::min(instance.items.size(), instance.snapshot.items.size());
    for (std::size_t i = 0; i < count; ++i) {
      const auto* area = instance.items[i].area;
      if (area == nullptr) {
        continue;
      }
      const auto windows = windowsForDockItem(
          platform, instance.snapshot.items[i], dockFilterOutput(instance.config, instance.output)
      );
      for (const auto& window : windows) {
        if (window.handle == nullptr || !platform.containsWlrToplevelHandle(window.handle)) {
          continue;
        }
        zwlr_foreign_toplevel_handle_v1_set_rectangle(
            window.handle, wlSurface, static_cast<std::int32_t>(std::lround(baseX + area->x())),
            static_cast<std::int32_t>(std::lround(baseY + area->y())),
            static_cast<std::int32_t>(std::lround(area->width())),
            static_cast<std::int32_t>(std::lround(area->height()))
        );
      }
    }
  }

  void dismissDockTooltip() { dismissDockTooltipImpl(); }

} // namespace shell::dock
