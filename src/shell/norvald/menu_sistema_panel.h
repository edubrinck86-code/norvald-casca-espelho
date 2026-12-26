#pragma once

// 22/12/2026 (ele: "o clique no bluetooth abriria o dropdown, volume também"): o menu de um ícone do sistema, embaixo
// dele. Contexto: "bluetooth", "network" ou "sound". O liga/desliga mora aqui dentro: um toque só no ícone desligava o
// Bluetooth, e com ele o mouse.

#include "shell/control_center/control_center_services.h"
#include "shell/panel/panel.h"

#include <cstdint>
#include <string>

class Flex;
class Glyph;
class Slider;
class Toggle;

class NorvaldMenuSistemaPanel : public Panel {
public:
  explicit NorvaldMenuSistemaPanel(ControlCenterServices services);

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  bool fitsContentHeight() const noexcept override { return true; }
  float measureContentHeight(Renderer& renderer, float contentWidth) override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  bool panelOpenNearClick() const override { return true; }
  bool isContextActive(std::string_view context) const override { return context == m_secao; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  void montar();
  void ligar(bool ligado);

  ControlCenterServices m_svc;
  std::string m_secao = "sound";
  bool m_sincronizando = false; // mostrar o volume não pode regravá-lo no PipeWire (mesma guarda do painel Sistema)
  std::uint32_t m_cascataId = 0;
  std::string m_assinatura;

  Flex* m_raiz = nullptr;
  Flex* m_lista = nullptr;
  Toggle* m_chave = nullptr;
  Slider* m_volume = nullptr;
  Glyph* m_iconeVolume = nullptr;
};
