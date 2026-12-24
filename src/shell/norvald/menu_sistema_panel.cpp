#include "shell/norvald/menu_sistema_panel.h"

#include "config/config_service.h"
#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"
#include "pipewire/pipewire_service.h"
#include "render/animation/animation_manager.h"
#include "shell/norvald/efeito_toque.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/sistema_pecas.h"
#include "ui/builders.h"
#include "ui/controls/slider.h"
#include "ui/controls/toggle.h"

#include <algorithm>

namespace e = norvald::estilo;

namespace {
  constexpr float kLargura = 320.0F;
  constexpr float kAlturaMaxima = 620.0F; // o teto (cabem 8 linhas); a de verdade vem de measureContentHeight
  constexpr const char* kPainel = "menu-sistema";
} // namespace

NorvaldMenuSistemaPanel::NorvaldMenuSistemaPanel(ControlCenterServices services) : m_svc(services) {}

float NorvaldMenuSistemaPanel::preferredWidth() const { return scaled(kLargura); }

float NorvaldMenuSistemaPanel::preferredHeight() const { return scaled(kAlturaMaxima); }

float NorvaldMenuSistemaPanel::measureContentHeight(Renderer& renderer, float contentWidth) {
  if (m_raiz == nullptr) {
    return 0.0F;
  }
  m_raiz->setSize(contentWidth, 0.0F);
  LayoutConstraints c;
  c.setExactWidth(contentWidth);
  return m_raiz->measure(renderer, c).height;
}

void NorvaldMenuSistemaPanel::create() {
  setRoot(ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = e::rGrupo * contentScale()}));
}

void NorvaldMenuSistemaPanel::onOpen(std::string_view context) {
  m_secao = context == "bluetooth" || context == "network" ? std::string(context) : std::string("sound");
  if (m_raiz == nullptr) {
    return;
  }
  montar();
  if (m_secao == "network" && m_svc.network != nullptr) {
    m_svc.network->requestScan();
  }
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = norvald::efeito::cascata(m_animations, m_raiz, contentScale());
}

void NorvaldMenuSistemaPanel::montar() {
  const float s = contentScale();
  m_volume = nullptr;
  m_iconeVolume = nullptr;
  m_assinatura.clear();
  m_raiz->clearChildren();
  const char* titulo = m_secao == "bluetooth" ? "Bluetooth" : m_secao == "network" ? "Wi-Fi" : "Som";
  m_raiz->addChild(ui::row(
      {.align = FlexAlign::Center, .gap = e::e2 * s, .paddingH = e::e2 * s},
      ui::label({.text = titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta(),
                 .flexGrow = 1.0F}),
      ui::toggle({.out = &m_chave, .toggleSize = ToggleSize::Small, .onChange = [this](bool on) { ligar(on); }})
  ));
  if (m_secao == "sound") {
    const double teto =
        m_svc.config != nullptr ? static_cast<double>(maxAudioVolume(m_svc.config->config().audio)) * 100.0 : 100.0;
    m_raiz->addChild(norvald::sistema::deslizante("volume", "Volume", &m_iconeVolume, &m_volume, s, [this](double v) {
      if (!m_sincronizando && m_svc.audio != nullptr) {
        m_svc.audio->setVolume(static_cast<float>(v / 100.0));
      }
    }, teto));
  }
  m_raiz->addChild(ui::column({.out = &m_lista, .align = FlexAlign::Stretch, .gap = e::e1 * s, .padding = e::e2 * s,
                               .fill = e::cartao(), .radius = e::raioCartao * s, .border = e::linha(),
                               .borderWidth = 1.0F}));
}

void NorvaldMenuSistemaPanel::ligar(bool ligado) {
  if (m_secao == "bluetooth" && m_svc.bluetooth != nullptr) {
    m_svc.bluetooth->setPowered(ligado);
  } else if (m_secao == "network" && m_svc.network != nullptr) {
    m_svc.network->setWirelessEnabled(ligado);
  } else if (m_secao == "sound" && m_svc.audio != nullptr) {
    m_svc.audio->setMuted(!ligado);
  }
}

void NorvaldMenuSistemaPanel::doUpdate(Renderer& /*renderer*/) {
  if (m_raiz == nullptr || m_lista == nullptr) {
    return;
  }
  std::vector<norvald::sistema::Item> itens;
  if (m_secao == "bluetooth") {
    m_chave->setChecked(m_svc.bluetooth != nullptr && m_svc.bluetooth->state().powered);
    itens = norvald::sistema::itensDeBluetooth(m_svc, kPainel);
  } else if (m_secao == "network") {
    m_chave->setChecked(m_svc.network != nullptr && m_svc.network->state().wirelessEnabled);
    itens = norvald::sistema::itensDeRede(m_svc, kPainel);
  } else {
    if (const AudioNode* saida = m_svc.audio != nullptr ? m_svc.audio->defaultSink() : nullptr; saida != nullptr) {
      // copia antes: mexer no deslizante pode refazer a lista de saídas e soltar o ponteiro
      const bool mudo = saida->muted;
      const double volume = saida->volume * 100.0;
      m_chave->setChecked(!mudo);
      m_iconeVolume->setGlyph(mudo ? "volume-off" : "volume");
      if (!m_volume->dragging()) {
        m_sincronizando = true;
        m_volume->setValue(volume);
        m_sincronizando = false;
      }
    }
    itens = norvald::sistema::itensDeSaida(m_svc, kPainel);
  }
  const std::string nova = norvald::sistema::assinatura(itens);
  if (nova != m_assinatura) {
    m_assinatura = nova;
    norvald::sistema::montarLista(*m_lista, std::move(itens), m_svc, kPainel, m_secao, contentScale(),
                                  [this] { return m_animations; });
  }
}

void NorvaldMenuSistemaPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldMenuSistemaPanel::onClose() {
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = 0;
  m_raiz = m_lista = nullptr;
  m_chave = nullptr;
  m_volume = nullptr;
  m_iconeVolume = nullptr;
  m_assinatura.clear();
  clearReleasedRoot();
}
