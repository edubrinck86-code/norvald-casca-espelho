#pragma once

// A gaveta da esquerda, entre a barra e o dock, aberta ao encostar o mouse na borda (BordaLateral).
// 26/12/2026 (protótipo aprovado): é a página de Downloads. O que chegou por último e as capturas, o que a pessoa guardou
// (~/.local/state/noctalia/prateleira.json, fica até ela tirar) e o que foi copiado. Clicar escolhe um arquivo e mostra o
// que dá para fazer com ele; arrastando um arquivo de fora, os mesmos destinos tomam a gaveta inteira.

#include "core/timer_manager.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/downloads_lista.h"
#include "shell/norvald/prateleira_acoes.h"
#include "shell/panel/panel.h"

#include <memory>
#include <string>
#include <vector>

class Button;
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

  float preferredWidth() const override { return scaled(326.0F); }
  float preferredHeight() const override { return scaled(590.0F); }
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "center_left"; }
  // como o painel da ilha: a bandeja é nossa. A moldura de vidro do sistema somava outra margem à nossa, cortava os
  // nomes e deslocava os destinos do arrasto (26/12)
  bool hasDecoration() const override { return false; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;
  void refazer(Renderer& renderer);
  void lerDownloads(); // redesenha só se algo mudou
  void redesenhar();
  void avisar(const std::string& frase); // embaixo, até a próxima abertura
  void agir(norvald::DestinoArrasto d, const std::string& caminho);
  void copiar(const std::string& caminho);
  void fixar(const std::string& caminho, bool fica);
  void mostrarDestinos();
  std::unique_ptr<Button> linhaDeArquivo(const std::string& caminho, const std::string& nome, const std::string& detalhe,
                                         bool guardado, Renderer& renderer);
  std::unique_ptr<Flex> acoes(const std::string& caminho);
  void aoArrastoEntrar();
  void aoArrastoMover(float y);
  void aoArrastoSair();
  void aoArrastoSoltar(const std::string& uriList, float y);
  void recolherDepois(int ms);
  void ler();

  ControlCenterServices m_svc;
  std::vector<std::string> m_itens; // caminhos dos arquivos guardados
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  std::vector<norvald::ItemRecente> m_recentes;
  std::string m_escolhido; // o arquivo com as ações à vista
  std::string m_aviso;
  std::uint64_t m_copiasVistas = 0;
  bool m_sujo = true;
  bool m_dentro = false;        // o mouse está sobre a prateleira
  bool m_arrastando = false;    // aberta pelo arrasto: mostra os destinos
  norvald::PrateleiraArrasto m_arrasto;
  float m_largura = 280.0F;    // largura que sobra dentro do painel (doLayout)
  float m_altura = 0.0F;        // altura real do painel, para achar o destino sob o arrasto
  wl_surface* m_superficie = nullptr;
  Timer m_fecha;
  Timer m_vigia; // só com a gaveta aberta

  InputArea* m_area = nullptr;
  Flex* m_raiz = nullptr;
  Flex* m_lista = nullptr;
};
