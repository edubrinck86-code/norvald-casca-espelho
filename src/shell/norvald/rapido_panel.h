#pragma once

// Norvald OS (13/12/2026): o painel rápido do protótipo aprovado (#rapido), nativo na casca.
// A cara é nossa; por baixo, os serviços da casca (PipeWire, NetworkManager, BlueZ, UPower, brilho, luz noturna),
// sem script nem processo a cada abertura. Substitui o plugin norvald/motor:rapido.

#include "shell/control_center/control_center_services.h"
#include "shell/norvald/pomodoro.h"
#include "shell/panel/panel.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>

class Button;
class Box;
class Flex;
class Glyph;
class Label;
class Slider;

class TrayWidget;

class NorvaldRapidoPanel : public Panel {
public:
  explicit NorvaldRapidoPanel(ControlCenterServices services);
  ~NorvaldRapidoPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  bool fitsContentHeight() const noexcept override { return true; }
  float measureContentHeight(Renderer& renderer, float contentWidth) override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "top_right"; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }

  // a bandeja monta os ícones no layout; quem hospeda o rápido chama antes do seu
  void prepararBandeja(Renderer& renderer);

private:
  // um botão da grade 2×3 (.rp-tog): quadro com ícone, título e o estado embaixo
  struct Interruptor {
    Button* botao = nullptr;
    Flex* quadro = nullptr;
    Box* placa = nullptr; // degradê do ligado, atrás do ícone
    Glyph* icone = nullptr;
    Label* estado = nullptr;
    bool pintado = false; // já foi pintado uma vez: a mola só toca na troca, não ao abrir
    bool ligado = false;
  };

  enum Qual : std::size_t { WiFi, Bluetooth, NaoPerturbe, LuzNoturna, Total };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  std::unique_ptr<Flex> deslizante(const char* glyph, const char* titulo, Glyph** icone, Slider** slider,
                                   std::function<void(double)> aoMudar, double maximo = 100.0);
  // aoAbrir: o cartão abre a lista (Wi-Fi, Bluetooth) e só o quadro do ícone liga/desliga, como no ChromeOS
  std::unique_ptr<Button> interruptor(Qual qual, const char* glyph, const char* titulo, std::function<void()> aoClicar,
                                      std::function<void()> aoAbrir = nullptr);
  void abrirLista(Qual qual);
  void refazerLista();
  std::unique_ptr<Flex> linha(const char* glyph, const char* titulo, Label** texto, Label** detalhe, Button** botao,
                              const char* rotulo, bool principal, std::function<void()> aoClicar);
  std::unique_ptr<Button> icone(const char* glyph, const char* dica, std::function<void()> aoClicar);

  void pintarInterruptor(Qual qual, bool ligado, const std::string& glyph, const std::string& estado);
  void trocarSaida();
  void mostrarBateria(int percentual);
  void executar(const std::string& comando);

  ControlCenterServices m_svc;
  Pomodoro m_pomodoro;
  bool m_sincronizando = false; // doUpdate mostrando o estado: os deslizantes não regravam

  Flex* m_raiz = nullptr;
  Slider* m_volume = nullptr;
  Slider* m_brilho = nullptr;
  Glyph* m_iconeVolume = nullptr;
  std::array<Interruptor, Total> m_interruptores{};
  Label* m_saida = nullptr;
  Label* m_pomodoroDetalhe = nullptr;
  Button* m_pomodoroBotao = nullptr;
  Label* m_cafeinaDetalhe = nullptr;
  Button* m_cafeinaBotao = nullptr;
  Glyph* m_iconeBateria = nullptr;
  Label* m_bateria = nullptr;
  // lista aberta embaixo da grade: redes ou aparelhos (Total = nenhuma)
  Qual m_lista = Total;
  std::unique_ptr<TrayWidget> m_bandeja;
  Flex* m_listaFlex = nullptr;
  std::string m_listaAssinatura; // só refaz a lista quando o que ela mostra mudou
  // v4 (21/12): cascata ao abrir e número da bateria que sobe de 0 (uma vez por abertura)
  std::uint32_t m_cascataId = 0;
  std::uint32_t m_contadorId = 0;
  bool m_contando = false;
  Flex* m_medidorBateria = nullptr; // 22/12: a bateria do rodapé é um medidor (padroes::medidor)
  float m_escalaBateria = 1.0F;
};
