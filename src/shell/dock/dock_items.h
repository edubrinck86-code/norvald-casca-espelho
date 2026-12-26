#pragma once

#include "render/animation/animation_manager.h"
#include "system/desktop_entry.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

class Box;
class ConfigService;
class Flex;
class CompositorPlatform;
class IconResolver;
class Image;
class InputArea;
class Label;
class Node;
class RenderContext;
struct DockConfig;

namespace shell::dock {

  struct DockInstance;
  struct DockSnapshot;

  struct DockItemView {
    InputArea* area = nullptr;
    std::array<Box*, 3> dotIndicators{};
    Box* minimizedIndicator = nullptr;
    Box* badge = nullptr;
    Label* badgeLabel = nullptr;
    // v4 (21/12/2026): luz de lareira sob o ícone, acesa no hover junto com a subida de ~4 px.
    Box* luz = nullptr;
    // Relevo (25/12/2026): a tecla do app e a sombra de dentro, à vista enquanto ele está em uso ou o botão está apertado.
    Box* tecla = nullptr;
    Box* afundada = nullptr;
    bool emUso = false;
    std::string tooltipText;
    Image* iconImage = nullptr;
    Node* iconNode = nullptr;
    float restMainPos = 0.0F;
    float restCrossPos = 0.0F;
    float hoverMainOffset = 0.0F;
    float dragMainOffset = 0.0F; // additional offset applied while dragging this item
    bool isDragGhost = false;    // drawn at reduced opacity as the placeholder slot
    float visualScale = -1.0F;
    float visualOpacity = -1.0F;
    AnimationManager::Id scaleAnimId = 0;
    AnimationManager::Id opacityAnimId = 0;
  };

  struct DockItemAction {
    DesktopEntry entry;
    std::string idLower;
    std::string startupWmClassLower;
    std::string windowLookupIdLower;
    std::string windowLookupWmClassLower;
  };

  struct DockItemModelDependencies {
    ConfigService& config;
  };

  struct DockItemSceneDependencies {
    DockItemModelDependencies model;
    RenderContext& renderContext;
    IconResolver& iconResolver;
  };

  struct DockItemCallbacks {
    std::function<void(DockInstance&, const DockItemAction&)> activateOrLaunch;
    std::function<void(DockInstance&)> toggleLauncher;
    // Espiada do ícone: o relógio dos 450 ms mora fora (DockEspiada); o dock só avisa o que o mouse faz.
    std::function<void(DockInstance&, const DockItemAction&, std::size_t itemIndex)> hoverEnter;
    std::function<void(DockInstance&)> hoverMotion;
    std::function<void(DockInstance&)> hoverLeave;
    std::function<void(DockInstance&)> hoverPress;
    std::function<void(DockInstance&, const DockItemAction&)> openItemMenu;
    // Drag-to-reorder: only called when the source item is pinned.
    std::function<void(DockInstance&, std::size_t itemIndex, float mainPos)> beginDrag;
    std::function<void(DockInstance&, float mainPos)> updateDrag;
    std::function<void(DockInstance&, bool commit)> endDrag;
  };

  std::string_view dockLauncherIconGlyph(const DockConfig& cfg);
  [[nodiscard]] std::unique_ptr<Flex> makeDockItemRow(const DockConfig& cfg, bool vertical);
  void rebuildItems(
      DockInstance& instance, DockItemSceneDependencies deps, const DockSnapshot& snapshot,
      const DockItemCallbacks& callbacks
  );
  void updateVisuals(DockInstance& instance, DockItemSceneDependencies deps, const DockSnapshot& snapshot);
  bool updateHoverZoom(DockInstance& instance, const DockSnapshot& snapshot, float deltaMs);
  bool syncHoverPointerFromScene(DockInstance& instance, const DockConfig& cfg, float sceneX, float sceneY);
  void clearHoverZoom(DockInstance& instance, const DockSnapshot& snapshot);
  void syncDockItemRestPositions(DockInstance& instance, const DockConfig& cfg);
  void applyDragVisuals(DockInstance& instance, const DockConfig& cfg);
  void clearDragVisuals(DockInstance& instance, const DockConfig& cfg);
  void syncDockMinimizeRectangles(DockInstance& instance, CompositorPlatform& platform);
  void dismissDockTooltip();
  // Pulo de quem está abrindo: o app ainda não tem janela para mostrar.
  void pularIcone(DockInstance& instance, const DockItemAction& action);
  std::size_t computeDragTargetIndex(const DockInstance& instance, const DockConfig& cfg, float mainPos);

} // namespace shell::dock
