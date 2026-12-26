#pragma once

// Norvald OS (14/12/2026): o cartão "Espaços de trabalho" do protótipo (#espacos), aberto pela pílula da esquerda.
// Cada espaço é uma área de trabalho do labwc com o nome da pasta em que se trabalha (EspacosNomes). "+ Novo espaço"
// lista as pastas do motor; a escolhida dá nome à próxima área livre, que abre na hora. Clicar num espaço troca.

#include "shell/control_center/control_center_services.h"
#include "shell/panel/panel.h"

#include <memory>
#include <string>
#include <vector>

class CompositorPlatform;
class Flex;
struct Workspace;

namespace norvald {
  // nome da pasta dada ao espaço; sem pasta, "Área N"
  std::string nomeDoEspaco(const Workspace& w);
  // as áreas em uso (com pasta, com janelas ou a aberta), uma por nome, na ordem do labwc
  std::vector<Workspace> espacosEmUso(CompositorPlatform* platform);
} // namespace norvald

class NorvaldEspacosPanel : public Panel {
public:
  explicit NorvaldEspacosPanel(ControlCenterServices services);
  ~NorvaldEspacosPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override { return scaled(500.0F); }
  float preferredHeight() const override { return scaled(420.0F); }
  bool fitsContentHeight() const noexcept override { return true; }
  float measureContentHeight(Renderer& renderer, float contentWidth) override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  // 14/12: os espaços passaram para o painel do centro; este cartão só escolhe a pasta, embaixo da hora
  std::string panelScreenPosition() const override { return "top_center"; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }

private:
  struct Trabalho {
    std::string nome;
    std::string raiz;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;
  void refazer();
  void lerTrabalhos();
  void novoEspaco(const Trabalho& t);

  ControlCenterServices m_svc;
  std::vector<Trabalho> m_trabalhos;
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  bool m_sujo = true;
  bool m_escolhendo = false; // "+ Novo espaço" aberto: mostra as pastas
  Flex* m_raiz = nullptr;
  Flex* m_grade = nullptr;
};
