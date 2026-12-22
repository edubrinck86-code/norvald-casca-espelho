#include "shell/norvald/ilha_icones.h"

#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"
#include "dbus/network/network_display.h"
#include "dbus/upower/upower_service.h"
#include "idle/idle_inhibitor.h"
#include "compositors/compositor_platform.h"
#include "ipc/ipc_service.h"
#include "pipewire/pipewire_service.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <linux/input-event-codes.h>
#include <utility>

namespace e = norvald::estilo;

namespace norvald::ilha {

  namespace {
    constexpr float kAlvo = 28.0F; // área do clique, maior que o desenho
    constexpr std::array<const char*, 6> kPagina = {"power", "power", "bluetooth", "network", "sound", "power"};
    constexpr std::array<const char*, 6> kGlifo = {"power", "caffeine-off", "bluetooth", "wifi", "volume", "battery-1"};
    constexpr float kPassoDoSom = 0.05F;
  } // namespace

  std::unique_ptr<Flex> IconesDoSistema::montar(float s, const Gancho& g) {
    auto linha = ui::row({.align = FlexAlign::Center, .gap = 2.0F * s});
    for (std::size_t i = 0; i < Quantos; ++i) {
      const auto qual = static_cast<Qual>(i);
      auto area = ui::inputArea({.out = &m_areas[i],
                                 .acceptedButtons = InputArea::buttonMask({BTN_LEFT, BTN_RIGHT}),
                                 .propagateEvents = false,
                                 .tooltipProvider = [this, i] { return TooltipContent{m_dicas[i]}; },
                                 .width = kAlvo * s, .height = kAlvo * s, .visible = false,
                                 .onEnter = [this, i, g](const InputArea::PointerData&) {
                                   g.entrou();
                                   m_glifos[i]->setOpacity(0.7F);
                                 },
                                 .onLeave = [this, i, g] {
                                   m_glifos[i]->setOpacity(1.0F);
                                   g.saiu();
                                 },
                                 .onClick = [this, qual](const InputArea::PointerData& d) { acao(qual, d.button); }});
      if (qual == Som) {
        area->setOnAxis([this](const InputArea::PointerData& d) {
          const AudioNode* saida = m_svc.audio != nullptr ? m_svc.audio->defaultSink() : nullptr;
          if (saida != nullptr && d.scrollSteps() != 0.0F) {
            m_svc.audio->setVolume(std::clamp(saida->volume - d.scrollSteps() * kPassoDoSom, 0.0F, 1.0F));
          }
        });
      }
      const float lado = kAlvo * s;
      auto centro = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = lado, .height = lado});
      centro->addChild(ui::glyph({.out = &m_glifos[i], .glyph = kGlifo[i], .glyphSize = e::iBotao * s,
                                  .color = e::tinta2()}));
      area->addChild(std::move(centro));
      linha->addChild(std::move(area));
    }
    sincronizar();
    return linha;
  }

  void IconesDoSistema::soltar() {
    m_glifos = {};
    m_areas = {};
  }

  void IconesDoSistema::mostrar(Qual qual, const char* glifo, bool ligado, std::string dica) {
    m_mudou = m_mudou || !m_areas[qual]->visible() || m_dicas[qual] != dica;
    m_areas[qual]->setVisible(true);
    m_mudou = m_glifos[qual]->setGlyph(glifo) || m_mudou;
    m_glifos[qual]->setColor(qual == Bateria || (qual == Cafeina && ligado) ? e::lareira()
                                                                            : ligado ? e::tinta() : e::tinta3());
    m_dicas[qual] = std::move(dica);
  }

  bool IconesDoSistema::sincronizar() {
    if (m_areas[Cafeina] == nullptr) {
      return false;
    }
    mostrar(Energia, "power", true, "Desligar, reiniciar ou suspender");
    if (m_svc.idleInhibitor != nullptr && m_svc.idleInhibitor->available()) {
      const bool on = m_svc.idleInhibitor->enabled();
      mostrar(Cafeina, on ? "caffeine-on" : "caffeine-off", on,
              on ? "Cafeína ligada: a tela não apaga" : "Cafeína: manter a tela acesa");
    }
    if (m_svc.bluetooth != nullptr && m_svc.bluetooth->hasStateSnapshot()) {
      const bool on = m_svc.bluetooth->state().powered;
      mostrar(Bluetooth, on ? "bluetooth" : "bluetooth-off", on, on ? "Bluetooth" : "Bluetooth desligado");
    }
    if (m_svc.network != nullptr && m_svc.network->available()) {
      const auto& r = m_svc.network->state();
      mostrar(WiFi, network_display::wifiGlyphForState(r), r.wirelessEnabled,
              !r.wirelessEnabled ? "Wi-Fi desligado" : r.connected && !r.ssid.empty() ? "Wi-Fi: " + r.ssid : "Wi-Fi");
    }
    if (const AudioNode* saida = m_svc.audio != nullptr ? m_svc.audio->defaultSink() : nullptr; saida != nullptr) {
      mostrar(Som, saida->muted ? "volume-off" : "volume", !saida->muted,
              saida->muted ? std::string("Sem som")
                           : std::format("Som em {}%", std::lround(saida->volume * 100.0F)));
    }
    if (m_svc.upower != nullptr) {
      const auto& b = m_svc.upower->state();
      if (bateriaPedeAtencao(b.isPresent, b.percentage)) {
        mostrar(Bateria, "battery-1", true, std::format("Bateria em {}%", std::lround(b.percentage)));
      } else {
        m_areas[Bateria]->setVisible(false);
      }
    }
    return std::exchange(m_mudou, false);
  }

  void IconesDoSistema::acao(Qual qual, std::uint32_t botao) {
    if (botao == BTN_RIGHT || qual == Bateria) {
      if (m_svc.ipc != nullptr) {
        (void)m_svc.ipc->execute(std::string("settings-open ") + kPagina[qual]);
      }
      return;
    }
    if (qual == Energia) {
      PanelManager::instance().openPanel("session", PanelOpenRequest{.output = IlhaControle::instancia().saida()});
      return;
    }
    if (qual == Cafeina) {
      m_svc.idleInhibitor->toggle();
      return;
    }
    abrirMenu(qual);
  }

  // o menu nasce embaixo do ícone: a ilha é centrada na tela, então a posição dele sai da distância ao meio dela
  void IconesDoSistema::abrirMenu(Qual qual) {
    PanelOpenRequest pedido{.output = IlhaControle::instancia().saida(), .context = kPagina[qual]};
    const Node* raiz = m_areas[qual];
    while (raiz->parent() != nullptr) {
      raiz = raiz->parent();
    }
    const auto* tela = m_svc.platform != nullptr ? m_svc.platform->findOutputByWl(pedido.output) : nullptr;
    if (tela != nullptr && tela->hasUsableGeometry()) {
      float x = 0.0F;
      float y = 0.0F;
      Node::absolutePosition(m_areas[qual], x, y);
      pedido.anchorX = static_cast<float>(tela->effectiveLogicalWidth()) * 0.5F
          + (x + m_areas[qual]->width() * 0.5F - raiz->width() * 0.5F);
      pedido.hasAnchorPosition = true;
    }
    PanelManager::instance().openPanel("menu-sistema", pedido);
  }

} // namespace norvald::ilha
