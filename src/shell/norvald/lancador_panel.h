#pragma once

// Norvald OS (14/12/2026): o lançador do protótipo (#lancador), nativo. Vidro de 640 px embaixo da pílula da hora:
// busca com lupa e "Esc", resultados em grupos (Apps, Documentos, Calculadora), linhas com ícone em quadro discreto,
// título e descrição, e o rodapé com os atalhos. Troca o lançador da Noctalia, que tem outro desenho de linha
// (moldura acesa, negrito, contorno no selecionado) e não tem grupos nem rodapé; ajustar por dentro seria remendo.
// Usa os mesmos provedores de busca da casca: apps, documentos do motor e calculadora.

#include "shell/control_center/control_center_services.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/panel/panel.h"
#include "system/icon_resolver.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Flex;
class Image;
class Input;
class Label;
class LauncherProvider;
class ScrollView;
struct LauncherResult;

class NorvaldLancadorPanel : public Panel {
public:
  explicit NorvaldLancadorPanel(ControlCenterServices services);
  ~NorvaldLancadorPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override { return scaled(640.0F); }
  float preferredHeight() const override { return scaled(560.0F); }
  bool fitsContentHeight() const noexcept override { return true; }
  float measureContentHeight(Renderer& renderer, float contentWidth) override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "top_center"; }
  // v4 (22/12): nasce da pílula da ilha e a cobre (ganchos do PanelManager)
  bool cobreAIlha() const override { return true; }
  float revelaDaLargura() const override { return norvald::ilha::kLarguraPilula; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::Exclusive; }
  InputArea* initialFocusArea() const override;

private:
  struct Item {
    LauncherProvider* provedor = nullptr;
    std::unique_ptr<LauncherResult> resultado;
  };
  struct Icone {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  void buscar();
  void refazerLista();
  void mover(int passo);
  void abrir(std::size_t indice);

  ControlCenterServices m_svc;
  IconResolver m_icones;
  std::unique_ptr<LauncherProvider> m_apps;
  std::unique_ptr<LauncherProvider> m_motor;
  std::unique_ptr<LauncherProvider> m_conta;

  std::string m_busca;
  std::vector<std::pair<std::string, std::vector<Item>>> m_grupos; // nome do grupo → itens
  std::vector<const Item*> m_ordem;                                // itens na ordem da tela (setas)
  std::vector<Flex*> m_linhas;
  std::vector<Icone> m_imagens;
  std::size_t m_sel = 0;
  bool m_suja = true;

  Flex* m_raiz = nullptr;
  Flex* m_buscaCampo = nullptr; // a linha da busca: leva o anel de cobre ao focar
  std::uint32_t m_cascataId = 0;
  InputArea* m_area = nullptr;
  Input* m_entrada = nullptr;
  ScrollView* m_rolagem = nullptr;
};
