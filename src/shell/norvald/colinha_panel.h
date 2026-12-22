#pragma once

// Norvald OS (22/12/2026): a "colinha" de atalhos, como o CheatSheet do Mac. Abre ao segurar o Cmd sozinho por ~1 s
// (o keyd emite uma tecla que o Wayfire liga a `panel-toggle colinha`; ver docs/os/v4/colinha-keyd-22-12.md).
// A lista vem do AtalhosCatalogo (a mesma da página Atalhos da Central); aqui só se desenha. Qualquer tecla, clique
// fora ou Esc fecha.

#include "shell/control_center/control_center_services.h"
#include "shell/panel/panel.h"

#include <cstdint>

class Flex;

class NorvaldColinhaPanel : public Panel {
public:
  explicit NorvaldColinhaPanel(ControlCenterServices services);
  ~NorvaldColinhaPanel() override;

  void create() override;
  void onClose() override;
  bool handleGlobalKey(std::uint32_t sym, std::uint32_t modifiers, bool pressed, bool preedit, bool repeat) override;

  float preferredWidth() const override { return scaled(1280.0F); }
  float preferredHeight() const override { return scaled(800.0F); }
  bool fillsWidth() const noexcept override { return true; }
  bool fillsHeight() const noexcept override { return true; }
  bool hasDecoration() const override { return false; }
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "center"; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::Exclusive; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void fechar();

  ControlCenterServices m_svc;
  Flex* m_raiz = nullptr;
};
