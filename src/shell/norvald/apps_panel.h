#pragma once

// Norvald OS (14/12/2026): a grade de apps do protótipo (#grade, estilo Launchpad), aberta pelo botão do dock.
// Tela cheia escurecida, busca em pílula no alto e os apps em 8 colunas, só fileiras inteiras (21/12).
// O lançador da Noctalia continua no Super (busca de apps, documentos do motor, conta); a grade é só para escolher app.

#include "shell/control_center/control_center_services.h"
#include "shell/panel/panel.h"
#include "system/icon_resolver.h"

#include <cstdint>
#include <string>
#include <vector>

class Box;
class Flex;
class Image;
class Input;
class ScrollView;
struct DesktopEntry;

class NorvaldAppsPanel : public Panel {
public:
  explicit NorvaldAppsPanel(ControlCenterServices services);
  ~NorvaldAppsPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override { return scaled(1280.0F); }
  float preferredHeight() const override { return scaled(800.0F); }
  bool fillsWidth() const noexcept override { return true; }
  bool fillsHeight() const noexcept override { return true; }
  bool hasDecoration() const override { return false; }
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "center"; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::Exclusive; }
  InputArea* initialFocusArea() const override;

private:
  struct Icone {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  void refazerGrade();
  void abrir(const DesktopEntry& app);
  void fechar();

  ControlCenterServices m_svc;
  IconResolver m_icones;
  std::vector<const DesktopEntry*> m_visiveis;
  std::vector<Icone> m_imagens;
  std::string m_busca;
  bool m_gradeSuja = true;

  Flex* m_raiz = nullptr;
  int m_fileirasApps = 0;
  Box* m_veu = nullptr; // o vidro em volta da grade (22/12: do tamanho da grade, no centro)
  Flex* m_pilula = nullptr; // a pílula da busca: leva o anel de cobre ao focar
  std::uint32_t m_cascataId = 0;
  bool m_cascataPendente = false; // v4: a grade chega em ondas por fileira, só ao abrir (não a cada busca)
  Input* m_entrada = nullptr;
  ScrollView* m_rolagem = nullptr;
};
