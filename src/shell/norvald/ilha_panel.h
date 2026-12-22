#pragma once

// 21/12/2026 (v4, U2): a ilha espiada (protótipo "a ilha é uma peça só", #pil-meio.espia): 780×200, canto 26, e três
// cartões embaixo: Próximo, Tocando e Avisos. Abre sozinha quando o mouse para na pílula da hora (IlhaControle) e fecha
// com folga de 300 ms; o clique num cartão abre o painel do meio. Sem teclado: não rouba o foco de quem está digitando.
// Ver ilha_medidas.h para o que ela faz com a barra (kCobreABarra) e INTEGRACAO-U2.md.

#include "shell/control_center/control_center_services.h"
#include "shell/norvald/ilha_cartoes.h"
#include "core/timer_manager.h"
#include "shell/panel/panel.h"
#include "ui/controls/flex.h"

#include <string>
#include <vector>

class NorvaldIlhaPanel : public Panel {
public:
  explicit NorvaldIlhaPanel(ControlCenterServices services);
  ~NorvaldIlhaPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "top_center"; }
  // v4 (22/12): nasce da pílula da ilha e a cobre (ganchos do PanelManager)
  bool cobreAIlha() const override { return true; }
  float revelaDaLargura() const override { return 216.0F; } // largura da pílula, medida ao vivo
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::None; }
  bool hasDecoration() const override { return false; }
  // fecha por saída do ponteiro (IlhaControle), não por clique fora: sem click shield, o clique chega ao app de trás
  bool dismissOnOutsideClick() const override { return false; }

private:
  struct Dados {
    norvald::ProximoCompromisso proximo;
    double fracaoDia = 0.0;
    std::string tocando; // assinaturaTocando
    norvald::ResumoAvisos avisos;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  [[nodiscard]] Dados lerDados() const;
  [[nodiscard]] static std::string assinatura(const Dados& d);
  void refazerCartoes();
  std::unique_ptr<Flex> cabeca() const;
  [[nodiscard]] std::string espacoAtivo() const;

  ControlCenterServices m_svc;
  Flex* m_raiz = nullptr;
  Flex* m_cartoes = nullptr;
  Timer m_relogio; // enquanto aberta: confere a cada 1 s se algo mudou (player, aviso, minuto) e só então redesenha
  norvald::ilha::CapaPendente m_capa;
  std::string m_assinatura;
  std::string m_espaco;
  bool m_suja = true;
};
