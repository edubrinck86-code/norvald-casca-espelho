#pragma once

// Norvald OS (14/12/2026): a gaveta rápida do protótipo (#lateral, "Prateleira rápida"): vidro de 280 px na
// esquerda, entre a barra e o dock, aberto ao encostar o mouse na borda (BordaLateral). Em cima o estado do motor;
// embaixo os arquivos guardados à mão. Versão 1 sem arrastar entre apps (a casca só arrasta dentro de si mesma):
// guarda com "Colar aqui" (Ctrl+C no Arquivos) e devolve com "Copiar" (cola em qualquer app). Lista em
// ~/.local/state/noctalia/prateleira.json.
// v4 (21/12): sai da borda ao arrastar um arquivo (destinos Mandar ao motor, Converter, Abrir com…) e aparece ~2 s
// quando o Arquivos recebe Cmd+C/X (recortado: 55% de opacidade, contorno cobre, "· recortado").

#include "core/timer_manager.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/prateleira_arrasto.h"
#include "shell/panel/panel.h"

#include <memory>
#include <string>
#include <vector>

class Flex;
class InputArea;
struct wl_surface;

class NorvaldPrateleiraPanel : public Panel {
public:
  explicit NorvaldPrateleiraPanel(ControlCenterServices services);
  ~NorvaldPrateleiraPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;
  bool handleGlobalKey(std::uint32_t sym, std::uint32_t modifiers, bool pressed, bool preedit, bool repeat) override;

  // 21/12 (v4): quem mapeia a superfície do painel (PanelManager) chama isto para o painel receber o arrasto
  // (wl_data_device só entrega para a superfície sob o ponteiro). nullptr desfaz.
  void aoSuperficie(wl_surface* superficie);
  void onPonteiro(bool dentro) override;
  void onSurfaceMapped(wl_surface* surface) override { aoSuperficie(surface); }
  // Cmd+C/X no Arquivos: relê a lista e, se `mostrar`, deixa a prateleira à vista por ~2 s
  void transito(bool mostrar);

  float preferredWidth() const override { return scaled(320.0F); }
  float preferredHeight() const override { return scaled(560.0F); }
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "center_left"; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;
  void refazer(Renderer& renderer);
  void lerMotor();
  void colar();
  void aoArrastoEntrar();
  void aoArrastoMover(float y);
  void aoArrastoSair();
  void aoArrastoSoltar(const std::string& uriList, float y);
  void recolherDepois(int ms);
  void ler();
  void gravar() const;

  ControlCenterServices m_svc;
  std::vector<std::string> m_itens; // caminhos dos arquivos guardados
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  bool m_motorNoAr = false;
  std::size_t m_motorTrabalhos = 0;
  std::string m_aviso; // "Nada para colar" etc., some na próxima abertura
  bool m_sujo = true;
  bool m_dentro = false;        // o mouse está sobre a prateleira
  bool m_arrastando = false;    // aberta pelo arrasto: mostra os destinos
  norvald::PrateleiraArrasto m_arrasto;
  float m_largura = 280.0F;    // largura que sobra dentro do painel (doLayout)
  float m_altura = 0.0F;        // altura real do painel, para achar o destino sob o arrasto
  wl_surface* m_superficie = nullptr;
  Timer m_fecha;

  InputArea* m_area = nullptr;
  Flex* m_raiz = nullptr;
  Flex* m_lista = nullptr;
};
